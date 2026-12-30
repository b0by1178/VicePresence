#include "settings.hpp"
#include <iostream>
#include <fstream>
using namespace vp;
int main(){
 std::ifstream in("dist/VicePresence.ini");auto base=parse_ini(in);auto p=Preferences::load(base);
 for(int l=0;l<LanguageCount;++l)for(int style=0;style<4;++style)for(int fmt=0;fmt<3;++fmt)for(int mode=0;mode<=int(Mode::ModMenu);++mode)for(int wanted:{-1,0,3,6})for(int variant=0;variant<4;++variant){
 p.values[Lang]=l;p.values[TextStyle]=style;p.values[LocationFormat]=fmt;p.values[CharacterFormat]=fmt;
 p.values[PreciseLocation]=fmt;p.values[ShowMoney]=variant==3;
 Snapshot s;s.mode=Mode(mode);s.character=variant==1?Character::Jason:Character::Lucia;
 s.zone="Port Gellhorn";s.wanted=int8_t(wanted);s.driving=variant==2;s.mission=variant==3?1:0;
 s.money=12345;std::strcpy(s.vehicle,"Banshee");s.discreet=variant==0;
 std::cout<<activity(p.apply(base),s,123).dump()<<'\n';
 }
}
