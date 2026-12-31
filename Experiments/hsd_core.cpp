#include <sstream>
#define main original_hsd_main
#include "hsd.cc"
#undef main
namespace bench {
std::string hsd_core(std::vector<std::vector<int>>& cs, std::vector<std::vector<int>>& obs, int n,int nv){
  IDManager ids;ids.reg_ids(nv);
  Options opt;
  // Options::parse lives in a separate translation unit. Use a fresh configured copy.
  static const Options configured=[](){
     Options o;
     char aa[]="hsd",bb[]="-e",cc[]="all",dd[]="-c",ee[]="-s";char* aargs[]={aa,bb,cc,dd,ee};
     if(!o.parse(5,aargs))throw std::runtime_error("HSD options");
     return o;
  }();
  opt=configured;
  ClauseSet system;
  for(auto& cl:cs)system.add_clause(cl);
  std::vector<int> selectors;
  for(int k=1;k<=n;++k)selectors.push_back(k);
  std::ostringstream capture;auto* prev=std::cout.rdbuf(capture.rdbuf());
  try{solve(system,selectors,obs,ids,opt);}catch(...){std::cout.rdbuf(prev);throw;}
  std::cout.rdbuf(prev);return capture.str();
}
}
