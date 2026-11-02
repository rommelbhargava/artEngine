#include "DrawPreparation.hpp"
#include <array>
#include <iostream>
using namespace art::qhwi_adapter;
int main(){
    DrawPreparation prep(5,[](auto i){return i==1||i==3||i==4;});
    std::array<bool,5> visible{true,true,false,false,true};std::array<float,5> depths{0,10,0,5,20};
    prep.Update([&](auto i){return visible[i];},[&](auto i){return depths[i];});
    if(prep.Opaque()!=std::vector<std::size_t>{0}||prep.Ordered()!=std::vector<std::size_t>{0,4,1})return 1;
    visible.fill(true);depths[1]=depths[4]=10;
    prep.Update([&](auto i){return visible[i];},[&](auto i){return depths[i];});
    if(prep.Ordered()!=std::vector<std::size_t>{0,2,1,4,3})return 2;
    visible.fill(false);prep.Update([&](auto i){return visible[i];},[&](auto i){return depths[i];});
    if(!prep.Ordered().empty()||!prep.Opaque().empty())return 3;
    std::cout<<"Visible queues preserve opaque order, transparent depth/ties, restoration and empty scenes\n";
}
