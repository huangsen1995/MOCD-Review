#include "Frontend/Worker.cpp"
#include <iostream>
using namespace mocd;
int main() {
    Result r; r.full={{1,2},{1,3}};
    Algorithm2Result a;a.faults={{1,"a"},{2,"b"},{3,"c"}};
    auto check=[&](DiagnosisFamily ds,bool expected) {
        a.diagnoses=std::move(ds);
        bool ok=true;
        try {source::CertifyIncremental(r,a);} catch(const std::exception& e) {
            ok=false;std::cout<<"reject "<<e.what()<<"\n";
        }
        if(ok!=expected)throw std::runtime_error("unexpected verification result");
    };
    check({{1},{2,3}},true);
    check({{1}},false);
    check({{1},{2}},false);
    check({{1},{2,3},{1,2}},false);
    check({{4}},false);
    r.full={};
    check({{}},true);
    check({},false);
    r.full={{}};
    check({},true);
    check({{}},false);
    std::cout<<"PASS 9 incremental audit tests\n";
}
