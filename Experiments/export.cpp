// Export the MOCD 32-bit uncompressed gate model. No diagnosis is performed here.
#include "Frontend/Source.h"
#include "Encoder.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <numeric>
using namespace mocd;
int main(int argc,char**argv) {
 try {
    if(argc!=2) throw std::runtime_error("expected case folder");
    std::string base=std::string(argv[1])+"/";
    std::ifstream code(base+"program.txt"), tests(base+"tests.txt");
    if (!code || !tests) throw std::runtime_error("missing input");
    std::string src((std::istreambuf_iterator<char>(code)),{});
    auto m=source::Lower(source::Parse(src,src.find("_Bool")==std::string::npos),32,{});
    auto l=BuildRegions(m.program);
    Region all;
    all.gates.resize(m.program.gates.size());
    std::iota(all.gates.begin(),all.gates.end(),0);
    auto cnf=EncodeRegion(m.program,l,all);
    std::ofstream out(base+"base.cnf"), obs(base+"observations.tsv"), locs(base+"lines.tsv");
    if(!out||!obs||!locs) throw std::runtime_error("cannot write");
    out<<"p cnf "<<l.fault.size()+l.wire.size()<<" "<<cnf.size()<<"\n";
    for (auto &cl:cnf){for(auto lit:cl)out<<lit<<" ";out<<"0\n";}
    for(auto &loc:m.locations)locs<<l.fault.at(loc.id)<<"\t"<<loc.id<<"\t"<<loc.line<<"\n";
    std::string row;
    while(std::getline(tests,row)){
      if(row.empty()) continue;
      std::istringstream r(row);
      std::vector<std::int64_t> values;
      std::int64_t v;while(r>>v)values.push_back(v);
      auto o=source::MakeTest(m,values);
      auto actual=source::Actual(m,o);
      auto ctx=MakeContext(m.program,l,o);
      obs<<actual<<"\t"<<values.back()<<"\t";
      for(auto &a:ctx.inputs)obs<<(a.second?a.first:-a.first)<<" ";
      for(auto &a:ctx.targets)obs<<(a.second?a.first:-a.first)<<" ";
      obs<<"0\n";
    }
 }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
