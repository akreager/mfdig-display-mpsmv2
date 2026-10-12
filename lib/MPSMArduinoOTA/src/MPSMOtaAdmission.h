#pragma once
#include <cstddef>
namespace mpsm_ota {
// Wi-Fi-only recovery is explicit and restricted to AP-only mode. It is never
// an automatic no-password fallback for station/LAN maintenance.
inline bool admission(bool localApOnly,std::size_t passwordBytes,bool apModeOnly){return localApOnly?apModeOnly:passwordBytes==32;}
inline bool peerAllowed(bool localApOnly,unsigned a,unsigned b,unsigned c,unsigned d){return !localApOnly||(a==192&&b==168&&c==4&&d>1&&d<255);}
}
