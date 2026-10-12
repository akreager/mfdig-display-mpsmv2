#pragma once

#include <stddef.h>
#include <stdint.h>

// The actual vendored OTA receiver uses this loop; host tests supply Arduino-
// style Client/Update/Clock mocks. No sockets, globals or flash primitives here.
namespace mpsm_ota {
enum class Result { Ok, Incomplete, Timeout, UpdateError, ReadError, AckError, EndError };
constexpr uint32_t kIdleMs = 30000;
constexpr uint32_t kTotalMs = 15 * 60 * 1000;

template <class Updater> void abortUpdate(Updater& update) {
  if (update.isRunning()) {
    // ESP8266 3.1.2: checked overflow resets without writing or RTC commit.
    // end(false) is NOT an abort after EOF. Preserve existing SDK flash errors.
    uint8_t byte = 0;
    update.write(&byte, update.size() + 1);
  }
}

template <class Client, class Updater, class Clock, class Progress>
Result receive(Client& client, Updater& update, Clock& clock, Progress progress,
               uint32_t declared, uint32_t idleMs = kIdleMs,
               uint32_t totalMs = kTotalMs) {
  const uint32_t started = clock.now();
  uint32_t lastData = started, lastPoll = started, total = 0;
  alignas(4) uint8_t buffer[512];
  auto fail = [&](Result error) {
    abortUpdate(update);
    return error;
  };
  if (!declared || update.size() != declared) return fail(Result::Incomplete);
  while (total < declared) {
    const uint32_t now = clock.now();
    if (uint32_t(now - started) >= totalMs || uint32_t(now - lastData) >= idleMs)
      return fail(Result::Timeout);
    if (uint32_t(now - lastPoll) >= 50) {
      progress(total, declared);  // Pumps the owner's safety monitor while waiting.
      lastPoll = now;
    }
    if (update.hasError() || !update.isRunning()) return fail(Result::UpdateError);
    const int available = client.available();
    if (available < 0) return fail(Result::ReadError);
    if (!available) {
      if (!client.connected()) return fail(Result::Incomplete);
      // No waited-- underflow, no zero-write busy loop. Both deadlines advance.
      clock.pause(1);
      continue;
    }
    size_t wanted = size_t(available);
    if (wanted > sizeof(buffer)) wanted = sizeof(buffer);
    if (wanted > declared - total) wanted = declared - total;
    const int received = client.read(buffer, wanted);
    if (received < 0 || size_t(received) > wanted) return fail(Result::ReadError);
    if (!received) { clock.pause(1); continue; }
    const size_t written = update.write(buffer, size_t(received));
    if (written != size_t(received) || update.hasError() || !update.isRunning())
      return fail(Result::UpdateError);
    total += written;
    lastData = clock.now();
    progress(total, declared);
    lastPoll = lastData;
    if (update.hasError() || !update.isRunning()) return fail(Result::UpdateError);
    if (!client.print(written)) return fail(Result::AckError);
    clock.pause(1);  // Yield WiFi, watchdog and other cooperative work.
  }
  progress(total, declared);
  if (update.hasError() || !update.isRunning()) return fail(Result::UpdateError);
  if (uint32_t(clock.now() - started) >= totalMs) return fail(Result::Timeout);
  // isFinished() alone becomes true after core reset! Require exact reservation
  // and count as well as a running, error-free Update object before end.
  if (total != declared || update.size() != declared || !update.isFinished())
    return fail(Result::Incomplete);
  if (!update.end(false)) return fail(Result::EndError);
  return Result::Ok;
}
}  // namespace mpsm_ota
