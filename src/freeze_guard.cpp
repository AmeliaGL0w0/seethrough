#include "freeze_guard.hpp"

#include <android/log.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <pthread.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" char** environ;

namespace {
constexpr int64_t kStallThresholdMs = 15000;
constexpr useconds_t kPollIntervalUs = 250000;

// Atomic-only cross-thread state. No Unity API calls on the watchdog thread.
std::atomic<bool> enabled{false};
std::atomic<bool> started{false};
std::atomic<int> armedSession{0};
std::atomic<int64_t> armedAtMs{0};
std::atomic<int64_t> lastUnityUpdateMs{0};

int64_t NowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void RecoverFromStall(int session, int64_t stallMs) {
  // SIGSTOP suspends *all* threads in Beat Saber. A thread inside the game
  // cannot send the matching SIGCONT while stopped. Spawn an external
  // same-UID helper first. No root access or ADB is needed for the signals.
  // The EXIT trap is an extra CONT attempt if the shell exits unexpectedly.
  const long pid = static_cast<long>(getpid());
  char command[256];
  int length = std::snprintf(command, sizeof(command),
      "trap 'kill -CONT %ld 2>/dev/null' EXIT; "
      "kill -STOP %ld || exit 2; sleep 0.2; "
      "kill -CONT %ld; trap - EXIT", pid, pid, pid);
  if (length <= 0 || static_cast<size_t>(length) >= sizeof(command)) {
    __android_log_print(ANDROID_LOG_ERROR, "Transparency",
                        "FREEZE_GUARD command formatting failed");
    return;
  }

  char shell[] = "sh";
  char opt[] = "-c";
  char* const args[] = {shell, opt, command, nullptr};
  pid_t helperPid = -1;
  __android_log_print(ANDROID_LOG_WARN, "Transparency",
                      "FREEZE_GUARD timeout: session=%d stalledMs=%lld; starting STOP/CONT helper",
                      session, static_cast<long long>(stallMs));

  const int result = posix_spawn(&helperPid, "/system/bin/sh",
                                 nullptr, nullptr, args, environ);
  if (result != 0) {
    __android_log_print(ANDROID_LOG_ERROR, "Transparency",
                        "FREEZE_GUARD posix_spawn failed: errno=%d", result);
    return;
  }

  // The watchdog thread pauses with the rest of Beat Saber during SIGSTOP.
  // The external shell resumes the process, allowing waitpid to finish.
  int status = 0;
  pid_t waited;
  do {
    waited = waitpid(helperPid, &status, 0);
  } while (waited == -1 && errno == EINTR);
  __android_log_print(ANDROID_LOG_WARN, "Transparency",
                      "FREEZE_GUARD helper finished: pid=%ld wait=%ld status=%d",
                      static_cast<long>(helperPid), static_cast<long>(waited), status);
}

void* WatchdogThread(void*) {
  pthread_setname_np(pthread_self(), "STFreezeGuard");
  for (;;) {
    usleep(kPollIntervalUs);
    if (!enabled.load(std::memory_order_acquire)) continue;

    const int session = armedSession.load(std::memory_order_acquire);
    if (session == 0) continue;

    const int64_t now = NowMs();
    const int64_t armed = armedAtMs.load(std::memory_order_acquire);
    const int64_t heartbeat = lastUnityUpdateMs.load(std::memory_order_acquire);
    if (armed <= 0 || now - armed < kStallThresholdMs ||
        now - heartbeat < kStallThresholdMs) continue;

    // Exactly one attempt per transition. EnterMenu/EnterLevel cancel the
    // armed session; a successful cancellation wins the compare/exchange.
    int expected = session;
    if (!armedSession.compare_exchange_strong(expected, 0,
                                              std::memory_order_acq_rel)) continue;
    if (!enabled.load(std::memory_order_acquire)) continue;
    RecoverFromStall(session, now - heartbeat);
  }
  return nullptr;
}
} // namespace

namespace FreezeGuard {
void SetEnabled(bool value) {
  if (value && !started.load(std::memory_order_acquire)) {
    bool expected = false;
    if (started.compare_exchange_strong(expected, true)) {
      pthread_t thread;
      const int result = pthread_create(&thread, nullptr, WatchdogThread, nullptr);
      if (result == 0) {
        pthread_detach(thread);
        __android_log_print(ANDROID_LOG_INFO, "Transparency",
                            "FREEZE_GUARD native watchdog started; stall threshold=%lld ms",
                            static_cast<long long>(kStallThresholdMs));
      } else {
        started.store(false, std::memory_order_release);
        __android_log_print(ANDROID_LOG_ERROR, "Transparency",
                            "FREEZE_GUARD pthread_create failed: errno=%d", result);
        return;
      }
    }
  }
  enabled.store(value, std::memory_order_release);
  if (!value) Cancel("Disabled");
}

void Arm(int session) {
  if (!enabled.load(std::memory_order_acquire) || session <= 0) return;
  const int64_t now = NowMs();
  lastUnityUpdateMs.store(now, std::memory_order_release);
  armedAtMs.store(now, std::memory_order_release);
  armedSession.store(session, std::memory_order_release);
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "FREEZE_GUARD armed: session=%d timeout=%lld ms",
                      session, static_cast<long long>(kStallThresholdMs));
}

void Cancel(char const* source) {
  const int oldSession = armedSession.exchange(0, std::memory_order_acq_rel);
  if (oldSession != 0) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "FREEZE_GUARD cancelled: source=%s session=%d",
                        source, oldSession);
  }
}

void Pulse() {
  if (enabled.load(std::memory_order_relaxed)) {
    lastUnityUpdateMs.store(NowMs(), std::memory_order_release);
  }
}
} // namespace FreezeGuard
