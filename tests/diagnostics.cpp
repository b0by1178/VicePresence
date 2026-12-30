#include "diag.hpp"
#include "settings.hpp"
#include <iostream>
#include <stdexcept>
using namespace vp;
static void require(bool yes,const char* name){
    if(!yes)throw std::runtime_error(name);
}
int main(){
    LogRing ring;LogBatch batch;
    ring.push("disabled",true);batch.stage(ring);
    require(!batch.pending(),"disabled ring");
    ring.on=true;ring.push("initial",true);batch.stage(ring);
    require(batch.pending(),"stage initial");
    const auto initial=batch.text;
    require(!batch.write([](std::string_view){return false;}),"write failure");
    require(batch.text==initial,"retain failed batch");
    for(size_t i=0;i<LogRing::capacity+5;++i)ring.push("new record",true);
    batch.stage(ring);
    require(batch.text==initial,"bounded staging under failure");
    std::string written;
    require(batch.write([&](std::string_view text){written+=text;return true;}),"successful retry");
    require(!batch.pending()&&written==initial,"retry batch exactly");
    batch.stage(ring);
    require(batch.text.find("5 lineas descartadas")!=std::string::npos,"overflow accounting");
    require(batch.text.find("new record")!=std::string::npos,"new records survived retry");
    require(batch.write([](std::string_view){return true;}),"drain next batch");
    // A 3-byte UTF-8 sequence crossing the line cap must not be cut in half.
    ring.push(std::string(198,'a')+"€",true);batch.stage(ring);
    require(batch.text.find("€")==std::string::npos,"truncated UTF-8 boundary");
    require(batch.text.find(std::string(198,'a')+"\r\n")!=std::string::npos,"prefix preserved");
    require(batch.write([](std::string_view){return true;}),"drain UTF-8 record");
    ring.on=false;ring.push("after disabling",true);batch.stage(ring);
    require(!batch.pending(),"no records after disabling");
    KeyTiming keys;keys.record(2000,1);keys.record(3000,2);
    require(keys.reads==3&&keys.ns==5000&&keys.maxNs==3000,"closed key timing");
    keys={};require(!keys.reads&&!keys.ns&&!keys.maxNs,"key timing reset");
    PhaseWindow phases;
    const std::array<uint64_t,PhaseCount> a={10000,400000,10000,20000,10000};
    const std::array<uint64_t,PhaseCount> b={10000,10000,10000,600000,10000};
    phases.record(a,true,500000);phases.record(b,false,500000);
    require(phases.ticks==2&&phases.menuTicks==1&&phases.overBudget==1,"phase counters");
    require(phases.max[MenuPhase]==400000&&phases.max[SamplePhase]==600000,"independent phase maxima");
    require(phases.peak==b&&phases.peakNs==640000&&!phases.peakMenu,"same-tick peak attribution");
    phases={};require(phases.ticks==0&&phases.peakNs==0,"phase reset");
    auto prefs=Preferences::load(Config{});
    require(!prefs.values[Log]&&!prefs.values[Perf],"defaults off");
    prefs.values[Perf]=1;
    auto roundTrip=Preferences::load(Config{},prefs.apply(Config{}));
    require(roundTrip.values[Perf]&&!roundTrip.values[Log],"independent performance setting");
    require(prefs.same_activity(Preferences::load(Config{})),"diagnostics do not change Discord activity");
    std::cout<<"PASS diagnostic flags, staging, retry and bounded overflow\n";
}
