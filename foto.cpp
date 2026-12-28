// Arregla el modo foto de GTA VI (PPSA01547 01.003.001) sobre KytyPS5-Native. Biblioteca aparte (LD_PRELOAD).
// El juego pide la captura a la consola (sceShareCaptureScreenshot) y espera su aviso; Kyty contesta "no soportado".
// Aquí la petición se acepta, foto.sh guarda la imagen y se deja en la cola del juego el mismo resultado que
// dejaría su función de aviso.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <fcntl.h>
#include <sched.h>
#include <spawn.h>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

extern char** environ;

namespace {

constexpr uint64_t BASE = 0x900000000;
constexpr uint64_t PLT = 0x8EC6BA0, GOT = 0xA346488; // enlace del juego a sceShareCaptureScreenshot
constexpr uint64_t CALL = 0x6BF3CB4;                 // único sitio desde donde la pide
constexpr uint64_t WAIT = 0xC2DA940;                 // espera: +10 sitio, +14 avisos en cola, +18 cola, +28 petición
constexpr uint8_t  PLT_CODE[6]   = {0xFF, 0x25, 0xE2, 0xF8, 0x47, 0x01};
constexpr uint8_t  CALL_CODE[31] = {0x48, 0x8B, 0x35, 0x7D, 0x6C, 0x6E, 0x05, 0x48, 0x8D, 0xBD, 0x50, 0xFF, 0xFF, 0xFF, 0xC5, 0xF8,
                                    0x57, 0xC0, 0xC5, 0xFC, 0x11, 0x07, 0x48, 0x83, 0xC6, 0x28, 0xE8, 0xCD, 0x2E, 0x2D, 0x02};
constexpr int      NOT_SUPPORTED = static_cast<int>(0x81960007);

using namespace std::chrono_literals;

template <class T>
T* At(uint64_t rva) {
	return reinterpret_cast<T*>(BASE + rva);
}

std::string          g_dir;
std::atomic<int32_t> g_asked {0};
std::atomic<int32_t> g_next {1};

// La llama el juego en su propio hilo: solo apunta la petición.
__attribute__((sysv_abi)) int CaptureHook(const void* /*param*/, int32_t* id) {
	if (reinterpret_cast<uint64_t>(id) != BASE + WAIT + 0x28) {
		if (id != nullptr) {
			*id = -1;
		}
		return NOT_SUPPORTED;
	}
	const int32_t n = g_next.fetch_add(1);
	__atomic_store_n(id, n, __ATOMIC_SEQ_CST);
	g_asked.store(n);
	return 0;
}

// Lectura que no puede cerrar el juego si la memoria aún no existe.
bool Read(uint64_t a, void* out, size_t n) {
	static int fd[2] = {-1, -1};
	if (fd[0] < 0 && pipe2(fd, O_CLOEXEC | O_NONBLOCK) != 0) {
		return false;
	}
	const ssize_t w = write(fd[1], reinterpret_cast<const void*>(a), n);
	return w > 0 && read(fd[0], out, static_cast<size_t>(w)) == static_cast<ssize_t>(n);
}

// Ejecuta foto.sh; 0 = foto guardada.
int TakePhoto() {
	std::vector<char*> env;
	for (char** e = environ; *e != nullptr; e++) {
		if (std::strncmp(*e, "LD_PRELOAD=", 11) != 0) {
			env.push_back(*e);
		}
	}
	env.push_back(nullptr);
	std::string sh     = g_dir + "foto.sh";
	char        bin[]  = "/bin/sh";
	char*       argv[] = {bin, sh.data(), nullptr};
	pid_t       pid    = 0;
	if (posix_spawn(&pid, bin, nullptr, nullptr, argv, env.data()) != 0) {
		return -1;
	}
	int st = 0;
	while (waitpid(pid, &st, 0) < 0) {
		if (errno != EINTR) {
			return -2;
		}
	}
	return WIFEXITED(st) ? WEXITSTATUS(st) : -3;
}

// Deja el resultado como lo haría el aviso del juego: 0 = bien, 1 = error.
bool Answer(int32_t id, int32_t result) {
	auto* size = At<uint32_t>(WAIT + 0x14);
	auto* wait = At<int32_t>(WAIT + 0x28);
	for (int i = 0; i < 500; i++, std::this_thread::sleep_for(10ms)) {
		if (__atomic_load_n(wait, __ATOMIC_SEQ_CST) != id) {
			return false;
		}
		int32_t* list = *At<int32_t*>(WAIT + 0x18);
		if (__atomic_load_n(size, __ATOMIC_SEQ_CST) == 0 && *At<uint32_t>(WAIT + 0x10) > 0 && list != nullptr) {
			list[0] = result;
			__atomic_store_n(wait, -1, __ATOMIC_SEQ_CST);
			__atomic_store_n(size, 1U, __ATOMIC_SEQ_CST);
			return true;
		}
	}
	return false;
}

void Main() {
	cpu_set_t all;
	CPU_ZERO(&all);
	for (long i = 0, n = sysconf(_SC_NPROCESSORS_CONF); i < n && i < CPU_SETSIZE; i++) {
		CPU_SET(i, &all);
	}
	sched_setaffinity(0, sizeof(all), &all);
	const char* rt  = std::getenv("XDG_RUNTIME_DIR");
	FILE*       log = std::fopen((std::string(rt != nullptr ? rt : "/tmp") + "/kyty-foto.log").c_str(), "we");
	if (log == nullptr) {
		return;
	}
	setvbuf(log, nullptr, _IOLBF, 0);
	const auto hook  = reinterpret_cast<uint64_t>(&CaptureHook);
	bool       found = false;
	for (int i = 0; i < 900 && !found; i++, std::this_thread::sleep_for(200ms)) {
		uint8_t  a[sizeof(PLT_CODE)] {}, b[sizeof(CALL_CODE)] {};
		uint64_t to = 0;
		found = Read(BASE + PLT, a, sizeof(a)) && std::memcmp(a, PLT_CODE, sizeof(a)) == 0 && Read(BASE + CALL, b, sizeof(b)) &&
		        std::memcmp(b, CALL_CODE, sizeof(b)) == 0 && Read(BASE + GOT, &to, sizeof(to)) && to > 0x10000000000;
	}
	if (!found) {
		std::fprintf(log, "no es GTA VI 01.003.001 (PPSA01547): no se ha cambiado nada\n");
		return;
	}
	std::fprintf(log, "juego reconocido, modo foto listo\n");
	for (;; std::this_thread::sleep_for(20ms)) {
		if (__atomic_load_n(At<uint64_t>(GOT), __ATOMIC_RELAXED) != hook) { // también si Kyty rehace los enlaces
			__atomic_store_n(At<uint64_t>(GOT), hook, __ATOMIC_SEQ_CST);
		}
		const int32_t id = g_asked.exchange(0);
		if (id == 0) {
			continue;
		}
		const auto t  = std::chrono::steady_clock::now();
		const int  rc = TakePhoto();
		const bool ok = Answer(id, rc == 0 ? 0 : 1);
		char       now[32] {};
		const auto s = std::time(nullptr);
		tm         l {};
		std::strftime(now, sizeof(now), "%T", localtime_r(&s, &l));
		std::fprintf(log, "%s foto %d: foto.sh %d, %s, %lld ms\n", now, id, rc, ok ? "juego avisado" : "el juego ya no esperaba",
		             static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t).count()));
	}
}

bool IsGame() {
	char          exe[4096] = {};
	const ssize_t n         = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
	const char*   name      = n > 0 ? std::strrchr(exe, '/') : nullptr;
	if (name == nullptr || std::strncmp(name, "/kyty_emulator", 14) != 0) {
		return false;
	}
	FILE*       f = std::fopen("/proc/self/cmdline", "re");
	std::string args;
	char        b[1024];
	for (size_t got; f != nullptr && (got = std::fread(b, 1, sizeof(b), f)) > 0;) {
		args.append(b, got);
	}
	if (f != nullptr) {
		std::fclose(f);
	}
	return args.find(std::string("\0--game\0", 8)) != std::string::npos;
}

__attribute__((constructor)) void OnLoad() {
	static std::atomic<bool> started {false};
	Dl_info                  me {};
	if (!IsGame() || started.exchange(true) || dladdr(reinterpret_cast<void*>(&IsGame), &me) == 0) {
		return;
	}
	g_dir = me.dli_fname;
	g_dir.erase(g_dir.rfind('/') + 1);
	std::thread(Main).detach();
}

} // namespace
