#include "recovery_gesture.hpp"
#include <cassert>
#include <iostream>
using E=mpsm_app::RecoveryEvent;
int main(){mpsm_app::RecoveryGesture g;
assert(g.update(true,true,0)==E::None);assert(g.update(true,true,7999)==E::None);
assert(g.update(true,true,8000)==E::Prompt);assert(g.update(false,true,8001)==E::None);
g.reset();g.update(true,true,100);assert(g.update(true,true,12100)==E::Qualified);
assert(g.update(false,true,12101)==E::Activate);assert(g.update(false,true,12102)==E::None);
g.update(true,true,1);g.update(true,true,13000);assert(g.update(false,false,13001)==E::None);
g.update(true,true,0xfffff000u);assert(g.update(true,true,0xfffff000u+12000u)==E::Qualified);
assert(g.update(false,true,0xfffff000u+12001u)==E::Activate);
for(unsigned duration=0;duration<16000;duration+=31){g.reset();g.update(true,true,1);g.update(true,true,1+duration);
 assert(g.update(false,true,2+duration)==(duration>=12000?E::Activate:E::None));}
std::cout<<"PASS: local recovery thresholds, release requirement, eligibility refusal and rollover.\n";}
