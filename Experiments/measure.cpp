// Timed in-memory entry points for the two MOCD engines and upstream HSD.
#include "Frontend/Worker.cpp"
#ifdef _WIN32
#define MOCD_EXPORT __declspec(dllexport)
#else
#define MOCD_EXPORT __attribute__((visibility("default")))
#endif
#include "Encoder.h"
#include "SharedProjection.h"
#include <numeric>
namespace bench {
using namespace mocd;
using Clock=std::chrono::steady_clock;
using Vec=std::vector<std::vector<int>>;
source::Model model;
std::vector<Observation> failed;
std::string msg;
extern std::string hsd_core(Vec&,Vec&,int,int);
long long ns(Clock::time_point t){return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count();}
extern "C" MOCD_EXPORT const char* prepare_model(const char* program,const char* inputs){
 try{
    model=source::Lower(source::Parse(program,std::string(program).find("_Bool")==std::string::npos),32,{});
    failed.clear(); std::istringstream in(inputs);std::string row;
    while(std::getline(in,row)){
        if(row.empty())continue;
        std::istringstream s(row); std::int64_t x;std::vector<std::int64_t> a;
        while(s>>x)a.push_back(x);
        auto o=source::MakeTest(model,a);
        if(source::Actual(model,o)==std::to_string(a.back()))throw std::runtime_error("unexpected passing test");
        failed.push_back(std::move(o));
    }
    externalModel=&source::Query; (void)LocalTiming();
    if(failed.empty()) throw std::runtime_error("no failing tests");
    return nullptr;
 }catch(const std::exception& e){msg=e.what();return msg.c_str();}
}
extern "C" MOCD_EXPORT const char* measure(int which, long long* timing, int* packet, int capacity){
 try{
    // Optional control: include formatting of every MOCD diagnosis, as HSD does internally.
    const bool format=(which==10 || which==13);
    if(format) which-=10;
    if(which==0 || which==3){
        Options cfg; cfg.maxVariables=7; cfg.budget=512; cfg.compress=true;cfg.reuse=true;
        Algorithm2Options cfg2;cfg2.mode=SplitMode::TwoStage;cfg2.smax=5;cfg2.epsilon=0.25;cfg2.tau=0.1;
        const auto begin=Clock::now();
        Result data;
        Algorithm2Result result;
        SharedStats st;
        bool shared = which==3 && TrySharedProjection(model.program,failed,cfg2,data,result,st);
        if (!shared) {
            data=Algorithm1(model.program,failed,cfg);
            const auto mid=Clock::now();
            result=Algorithm2(data,cfg2);
            timing[1]=ns(mid);
            timing[0]=std::chrono::duration_cast<std::chrono::nanoseconds>(mid-begin).count();
        } else {
            timing[1]=ns(begin)-st.prepareNs;
            timing[0]=st.prepareNs;
        }
        timing[3]=shared; timing[4]=st.queries;timing[5]=st.conflicts;timing[6]=st.passes;
        timing[7]=st.decisions;timing[8]=data.compressed.size();timing[9]=st.gates;
        std::ostringstream ss;
        for(auto&d:result.diagnoses){
            ss<<"c D: ";
            for(auto id:d)ss<<result.faults.at(id).substr(1)<<" ";
            ss<<"0\n";
        }
        msg=ss.str();
        if (format) timing[1]=ns(begin)-timing[0];
        return msg.c_str();
    }
    // Generate the full, uncompressed Boolean relation anew for every baseline call.
    const auto begin=Clock::now();
    const auto& prog=model.program;
    auto layout=BuildRegions(prog);
    Region all;all.gates.resize(prog.gates.size());std::iota(all.gates.begin(),all.gates.end(),0);
    auto clauses=EncodeRegion(prog,layout,all);
    const int n=static_cast<int>(layout.fault.size());
    const int nv=n+static_cast<int>(layout.wire.size());
    for(auto& cl:clauses)for(auto& v:cl)if(std::abs(v)<=n)v=-v;
    Vec obs;
    for(auto& test:failed){
        auto c=MakeContext(prog,layout,test);
        obs.emplace_back();
        for(auto& kv:c.inputs)obs.back().push_back(kv.second?kv.first:-kv.first);
        for(auto& kv:c.targets)obs.back().push_back(kv.second?kv.first:-kv.first);
    }
    timing[0]=ns(begin);timing[1]=0;
    if(which==1){
        auto t=Clock::now();
        msg=hsd_core(clauses,obs,n,nv);
        timing[1]=ns(t);
    }else msg.clear();
    // Transport and verification of CNF + observation order are outside the timer.
    int j=0;auto emit=[&](int x){if(j>=capacity)throw std::runtime_error("CNF packet capacity");packet[j++]=x;};
    emit(n);emit(nv);emit(static_cast<int>(clauses.size()));emit(static_cast<int>(obs.size()));
    for(const auto& cl:clauses){for(int v:cl)emit(v);emit(0);}
    for(const auto& o:obs){for(int v:o)emit(v);emit(0);}
    timing[2]=j;return msg.c_str();
 }catch(const std::exception&e){msg=std::string("ERROR ")+e.what();return msg.c_str();}
}
}
