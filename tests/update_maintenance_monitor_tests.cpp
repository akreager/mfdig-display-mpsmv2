#define MPSM_MAINTENANCE_MONITOR_HOST_TEST
#include "../app/maintenance_main.cpp"
#include <cassert>
#include <iostream>

int main() {
  const char* idle = "0,0,0,25,0,25,0,0,0,0,0,0,0";
  auto packet = [](const char* verb, const char* payload) {
    ui1::Packet out;
    strcpy(out.verb, verb); strcpy(out.payload, payload);
    return out;
  };
  int tests = 0;
  { BootstrapMonitor monitor; monitor.start(100);
    assert(!monitor.peer() && monitor.safe(101));
    assert(!monitor.safe(100 + mpsm::kUpdateSessionMs)); ++tests; }
  { BootstrapMonitor monitor; monitor.start(0); monitor.ingest(packet("STATE", idle), 100);
    assert(monitor.peer() && monitor.safe(101));
    assert(!monitor.safe(1600)); // Never falls back to operator mode after peer loss.
    ++tests; }
  { BootstrapMonitor monitor; monitor.start(0); monitor.ingest(packet("JOB", ",0,0"), 100);
    assert(monitor.peer() && !monitor.safe(101));
    monitor.ingest(packet("STATE", idle), 110); assert(monitor.safe(111)); ++tests; }
  { BootstrapMonitor monitor; monitor.start(0); monitor.ingest(packet("JOB", "part.gcode,100,0"), 100);
    monitor.ingest(packet("STATE", idle), 110); assert(!monitor.safe(111)); ++tests; }
  for (const char* unsafe : {"1,0,0,25,0,25,0,0,0,0,0,0,0", "2,0,0,25,0,25,0,0,0,0,0,0,0",
                           "3,0,0,25,0,25,0,0,0,0,0,0,0", "0,0,0,25,100,25,0,0,0,0,0,0,0",
                           "0,0,0,25,0,25,50,0,0,0,0,0,0", "0,0,0,25,0,25,0,0,0,0,0,0,1",
                           "0,0,0,nan,0,25,0,0,0,0,0,0,0", "0,0,0,25,0,inf,0,0,0,0,0,0,0",
                           "0,0,0,25,0,25,0,0,0,0,0,0", "0,0,0,25,0,25,0,0,0,0,0,0,0,extra"}) {
    BootstrapMonitor monitor; monitor.start(0); monitor.ingest(packet("STATE", unsafe), 100);
    monitor.ingest(packet("STATE", idle), 110); assert(!monitor.safe(111)); ++tests;
  }
  { BootstrapMonitor monitor; monitor.start(UINT32_MAX - 100);
    assert(monitor.safe(10)); assert(!monitor.safe(mpsm::kUpdateSessionMs)); ++tests; }
  std::cout << tests << " dedicated maintenance monitor tests passed\n";
}
