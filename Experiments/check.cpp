#include "SharedProjection.h"
#include <iostream>
#include <random>
#include <stdexcept>
using namespace mocd;
using U=unsigned;
static bool gate(Op op,bool a,bool b,bool c) {
    switch (op) {
        case Op::Copy:return a;
        case Op::Not:return !a;
        case Op::And:return a&&b;
        case Op::Or:return a||b;
        case Op::Xor:return a!=b;
        case Op::Mux:return a?b:c;
    }
    throw std::runtime_error("op");
}
struct TestGate {Op op;int a,b,c;U fault;};
int main(){
    std::mt19937 rnd(169850);
    Algorithm2Options cfg;cfg.mode=SplitMode::TwoStage;cfg.smax=5;
    externalModel=[](const CNF&,const Assignment&)->std::optional<Assignment>{throw std::runtime_error("external SAT");};
    int none=0,empty=0,mixed=0,multi=0,deep=0;
    for(int k=0;k<16000;++k){
        Program p;
        p.inputs={"p","q","r"};
        auto names=p.inputs;
        std::vector<TestGate> circuit;
        std::map<Name,int> index;
        int n=1+rnd()%8;
        for(int i=0;i<n;++i){
            auto op=Op(rnd()%6);
            int a=rnd()%names.size(), b=rnd()%names.size(), c=rnd()%names.size();
            std::vector<Name> args{names[a]};
            if(op!=Op::Not && op!=Op::Copy)args.push_back(names[b]);
            if(op==Op::Mux)args.push_back(names[c]);
            Name fault=rnd()%4 ? "comp"+std::to_string(rnd()%5) : "";
            U mask=0;
            if(!fault.empty()){
                int id=index.emplace(fault,int(index.size())+1).first->second;
                mask=1u<<(id-1);
            }
            names.push_back("s"+std::to_string(i));
            p.gates.push_back({names.back(),op,args,fault,"line"+fault});
            circuit.push_back({op,a,b,c,mask});
        }
        const U N=1u<<index.size();
        std::vector<char> feasible(N,1);
        std::vector<Observation> obs(1+rnd()%4);
        for(auto& t:obs) {
            int input=rnd()%8;
            for(int j=0;j<3;++j)t.input[p.inputs[j]]=bool(input&(1<<j));
            U known=0,target=0;
            for(int j=0;j<n;++j)if(j==n-1 || rnd()%3==0) {
                known|=1u<<j;
                bool expect=rnd()%2;
                if(expect)target|=1u<<j;
                t.expected[names[3+j]]=expect;
            }
            // Enumerate every possible gate-output vector independently, and identify
            // every component whose normal equation that vector would violate.
            std::vector<char> one(N);
            for(U v=0;v<(1u<<n);++v){
                if((v&known)!=target)continue;
                U wires=(v<<3)|input, need=0;
                bool valid=true;
                for(int j=0;j<n;++j){
                    auto& g=circuit[j];
                    bool z=gate(g.op,wires&(1u<<g.a),wires&(1u<<g.b),wires&(1u<<g.c));
                    if(z==bool(v&(1u<<j)))continue;
                    if(!g.fault){valid=false;break;}
                    need|=g.fault;
                }
                if(valid)for(U m=0;m<N;++m)if((m&need)==need)one[m]=1;
            }
            for(U m=0;m<N;++m)feasible[m]&=one[m];
        }
        Result result; Algorithm2Result ans; SharedStats stats;
        if(!TrySharedProjection(p,obs,cfg,result,ans,stats)||result.fault!=index)return 2;
        if(stats.passes>1)++multi;
        if(stats.decisions)++deep;
        DiagnosisFamily truth;
        for (U m=0;m<N;++m) {
            bool proj=true;
            for (const auto& c:result.compressed) {
                bool hit=false;
                for(int v:c)if(m&(1u<<(v-1)))hit=true;
                if(!hit)proj=false;
            }
            if(proj!=bool(feasible[m])){std::cerr<<"bad projection "<<k<<" "<<m<<"\n";return 3;}
            if(!feasible[m])continue;
            bool minimal=true;
            for(U s=0;s<m;++s)if((s&m)==s && feasible[s])minimal=false;
            if(minimal){
                Diagnosis d;
                for(U v=1;v<=index.size();++v)if(m&(1u<<(v-1)))d.insert(v);
                truth.insert(d);
            }
        }
        if(ans.diagnoses!=truth) {std::cerr<<"bad diagnosis "<<k<<"\n";return 4;}
        if(truth.empty())++none;
        else if(truth.begin()->empty())++empty;
        else if(std::any_of(truth.begin(),truth.end(),[&](auto& d){return d.size()!=truth.begin()->size();}))++mixed;
    }
    std::cout<<"PASS 16000 circuits. unsat="<<none<<" empty="<<empty<<" mixed="<<mixed<<" refined="<<multi<<" branched="<<deep<<std::endl;
    Program p;p.inputs={"x"};
    for(int i=1;i<=13;++i)p.gates.push_back({"g"+std::to_string(i),Op::Copy,{"x"},"c"+std::to_string(i),"stmt"});
    Observation t;t.input["x"]=false;t.expected["g13"]=true;
    Result result; Algorithm2Result answer; SharedStats stats;
    if(TrySharedProjection(p,{t},cfg,result,answer,stats))return 5;
    Options regular;regular.maxVariables=7;regular.budget=512;
    auto regional=Algorithm1(p,{t},regular);
    if(Algorithm2(regional,cfg).diagnoses!=DiagnosisFamily{{13}})return 6;
    std::cout<<"PASS 13-component fallback\n";
}
