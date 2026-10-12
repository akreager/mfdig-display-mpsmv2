#include "mpsm/quadrature.hpp"
#include <cassert>
#include <iostream>
int main(){mpsm::QuadratureDecoder d;d.reset(3);
const unsigned forward[]={1,0,2,3},reverse[]={2,0,1,3};
for(unsigned cycle=0;cycle<10000;cycle++){int value=0;for(auto s:forward)value+=d.edge(s);assert(value==1);}
for(unsigned cycle=0;cycle<10000;cycle++){int value=0;for(auto s:reverse)value+=d.edge(s);assert(value==-1);}
d.reset(3);int value=0;for(auto s:{1,3,1,0,1,0,2,0,2,3})value+=d.edge(s);assert(value==1);
d.reset(3);assert(d.edge(0)==0);assert(d.edge(3)==0);assert(d.edge(3)==0);
for(auto start:{0,1,2,3}){d.reset(start);assert(d.edge(start)==0);assert(d.edge(start^3)==0);}
std::cout<<"PASS: 20000 Gray cycles, bounce cancellation, diagonal rejection and no direction guessing.\n";}
