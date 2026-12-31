#include "Source.h"
#include <algorithm>
#include <sstream>
#include <cctype>

namespace source {
void CheckRange(std::int64_t x, int bits) {
    const auto limit = std::int64_t{1} << (bits-1);
    if (bits == 1 ? (x != 0 && x != 1) : (x < -limit || x >= limit))
        throw std::invalid_argument(bits==1 ? "布尔值只能是 0 或 1" : "数值超出有符号 "+std::to_string(bits)+" 位范围");
}
namespace {
const Name zero="K0", one="K1";
const Node& Strip(const Node& n) {
    if ((n.kind=="UnexposedExpr" || n.kind=="ParenExpr") && n.children.size()==1)
        return Strip(n.children[0]);
    return n;
}
bool Is(const Node& n,const Name& name) {
    return n.kind=="DeclRefExpr" && n.name==name;
}
bool HasOutput(const Node& n) {
    if ((n.kind=="CallExpr" && n.name=="printf") || Is(n,"cout")) return true;
    return std::any_of(n.children.begin(),n.children.end(),HasOutput);
}
struct Cell { Word bits; Name valid=zero; };
struct Builder {
    Model m;
    std::map<Name,Cell> env;
    std::set<Name> used, trusted;
    std::ostringstream log;
    bool started=false;
    Name GateOf(Op op, Word args, Name component={}, Name src={}) {
        auto& gates=m.program.gates;
        if (gates.size()>=16000) throw std::invalid_argument("超过 16000 个布尔门，请缩短函数或减小位宽");
        Name out="v"+std::to_string(gates.size()+1);
        gates.push_back({out,op,std::move(args),component,src});
        return out;
    }
    Name Inv(Name a) {
        return a==zero ? one : a==one ? zero : GateOf(Op::Not,{a});
    }
    Name Both(Name a,Name b) {
        if (a==zero || b==zero) return zero;
        return a==one ? b : b==one || a==b ? a : GateOf(Op::And,{a,b});
    }
    Name Either(Name a,Name b) {
        if (a==one || b==one) return one;
        return a==zero ? b : b==zero || a==b ? a : GateOf(Op::Or,{a,b});
    }
    Name Diff(Name a, Name b) {
        if (a==b) return zero;
        if (a==one) return Inv(b);
        if (b==one) return Inv(a);
        return a==zero ? b : b==zero ? a : GateOf(Op::Xor,{a,b});
    }
    Name Choose(Name c,Name a,Name b) {
        return c==one || a==b ? a : c==zero ? b : GateOf(Op::Mux,{c,a,b});
    }
    Name Truth(const Word& w) {
        Name b=zero;
        for (auto& x:w) b=Either(b,x);
        return b;
    }
    Word Cast(Word v,std::size_t width) {
        if (width==1) return {Truth(v)};
        v.resize(width,zero);
        return v;
    }
    Word Literal(const Node& n,std::int64_t value) {
        try { CheckRange(value,m.width); } catch(const std::exception& e){ n.Fail(e.what()); }
        Word r;
        for (int i=0;i<m.width;++i)
            r.push_back((static_cast<std::uint64_t>(value)>>i)&1 ? one : zero);
        return r;
    }
    void Invalid(Name cond, const Node& n) {
        if (cond!=zero) m.violations.emplace_back(GateOf(Op::Copy,{cond}),n.line);
    }
    // 前端位展开。低位到高位逐次计算进位，符号位判断有符号溢出。
    Word Sum(const Node& n,Word a,Word b,bool subtract, Name active) {
        Word r;
        Name carry=subtract ? one : zero;
        for (std::size_t i=0;i<a.size();++i) {
            auto y=subtract ? Inv(b[i]) : b[i];
            auto t=Diff(a[i],y);
            r.push_back(Diff(t,carry));
            carry=Either(Both(a[i],y),Both(t,carry));
        }
        auto unequal=Diff(a.back(),b.back());
        Invalid(Both(active,Both(subtract ? unequal : Inv(unequal),Diff(a.back(),r.back()))),n);
        return r;
    }
    Cell& Lookup(const Node& n) {
        if (!env.count(n.name)) n.Fail("未知变量或不支持的表达式 "+n.text);
        return env.at(n.name);
    }
    Word Expr(const Node& raw,Name active) {
        auto& n=Strip(raw);
        auto& a=n.children;
        if (n.kind=="IntegerLiteral" && n.type=="int") return Literal(n,std::stoll(n.name));
        if (n.kind=="CXXBoolLiteralExpr" || (n.kind=="DeclRefExpr" && (n.name=="true"||n.name=="false") && !env.count(n.name)))
            return {n.text=="true" ? one : zero};
        if (n.kind=="DeclRefExpr") {
            auto& v=Lookup(n);
            Invalid(Both(active,Inv(v.valid)),n);
            return v.bits;
        }
        if (n.kind=="UnaryOperator" && a.size()==1) {
            if (n.op=="-" && Strip(a[0]).kind=="IntegerLiteral" && Strip(a[0]).type.find("unsigned")==Name::npos)
                return Literal(n,-std::stoll(Strip(a[0]).name));
            auto x=Expr(a[0],active);
            if (n.op=="!") return {Inv(Truth(x))};
            if (n.op=="+") return Cast(x,m.width);
            if (n.op=="-") return Sum(n,Literal(n,0),Cast(x,m.width),true,active);
        }
        if (n.kind=="BinaryOperator" && a.size()==2) {
            auto x=Expr(a[0],active);
            // 右操作数只在相应短路条件下参与有效性检查。
            if (n.op=="&&" || n.op=="||") {
                auto b=Truth(x);
                auto y=Truth(Expr(a[1],Both(active,n.op=="&&" ? b : Inv(b))));
                return {n.op=="&&" ? Both(b,y) : Either(b,y)};
            }
            x=Cast(x,m.width);
            auto y=Cast(Expr(a[1],active),m.width);
            if (n.op=="+" || n.op=="-") return Sum(n,x,y,n.op=="-",active);
            Name r=zero;
            if (n.op=="==" || n.op=="!=") {
                for (std::size_t i=0;i<x.size();++i) r=Either(r,Diff(x[i],y[i]));
                return {n.op=="==" ? Inv(r) : r};
            }
            if (n.op=="<" || n.op=="<=" || n.op==">" || n.op==">=") {
                if (n.op==">" || n.op=="<=") x.swap(y);
                // 较高位不等时覆盖低位结论；补码的符号位与普通位相反。
                for (std::size_t i=0;i<x.size();++i)
                    r=Choose(Diff(x[i],y[i]),i+1==x.size() ? x[i] : y[i],r);
                return {n.op=="<=" || n.op==">=" ? Inv(r) : r};
            }
        }
        n.Fail("暂不支持表达式 "+n.text+" ("+n.kind+" "+n.op+")");
    }
    // 算法1 第01–02行之前，记录组件的原始范围。各位共享同一故障标识。
    Word Component(const Node& n,const Name& kind,Word value,Name guard) {
        Name id="c"+std::to_string(m.locations.size()+1);
        bool hard=trusted.count(id)!=0;
        m.locations.push_back({id,kind,n.text,n.line,n.begin,n.end,hard});
        Name src="第 "+std::to_string(n.line)+" 行 "+n.text;
        for (auto& b:value) b=GateOf(Op::Copy,{b},hard ? "" : id,src);
        log<<id<<(hard ? " [可信]" : "")<<"  "<<src<<"   guard="<<guard
           <<"   "<<value.front()<<".."<<value.back()<<"\n";
        return value;
    }
    // 赋值和返回的控制保护为硬约束。放松未执行语句时不得改写旧值。
    void Put(Word& dest,const Node& n,Word rhs,Name active,Name kind) {
        auto x=Component(n,kind,Cast(rhs,dest.size()),active);
        for (std::size_t i=0;i<dest.size();++i) dest[i]=Choose(active,x[i],dest[i]);
    }
    void Output(const Node& n,Word x,Name guard) {
        started=true;
        Put(m.output,n,x,guard,m.stream ? "输出" : "返回");
        m.multiple=Either(m.multiple,Both(m.emitted,guard));
        m.emitted=Either(m.emitted,guard);
    }
    void Declare(const Node& n) {
        if (n.type!="int" && n.type!="bool") n.Fail("仅支持 int 与 bool 变量");
        if (n.name.empty() || !used.insert(n.name).second) n.Fail("变量必须有名字且不能重名");
        env[n.name].bits.resize(n.type=="bool" ? 1 : m.width,zero);
    }
    void Input(const Node& n,Name guard) {
        if (started || guard!=one) n.Fail("输入须位于计算和分支之前");
        auto& v=Lookup(n);
        if (v.valid!=zero) n.Fail("请勿重复读取或覆盖已初始化的输入");
        for (std::size_t i=0;i<v.bits.size();++i) {
            v.bits[i]="i"+std::to_string(m.params.size()+1)+"_"+std::to_string(i);
            m.program.inputs.push_back(v.bits[i]);
        }
        v.valid=one;
        m.params.push_back({n.name,v.bits});
    }
    static void Chain(const Node& raw,const Name& op,std::vector<const Node*>& args) {
        auto& n=Strip(raw);
        if (n.kind=="BinaryOperator" && n.op==op && n.children.size()==2) {
            Chain(n.children[0],op,args);
            args.push_back(&Strip(n.children[1]));
        } else args.push_back(&n);
    }
    void IO(const Node& n,Name guard) {
        if (n.kind=="CallExpr" && n.children.size()>=3) {
            auto& a=n.children;
            auto fmt=Strip(a[1]).text;
            if (n.name=="printf" && a.size()==3 && (fmt=="\"%d\"" || fmt=="\"%d\\n\"")) {
                Output(n,Expr(a[2],guard),guard); return;
            }
            if (n.name=="scanf") {
                Name pattern="\"";
                for (std::size_t i=2;i<a.size();++i) {
                    auto& addr=Strip(a[i]);
                    if (addr.op!="&" || addr.children.size()!=1 || Strip(addr.children[0]).type!="int")
                        n.Fail("scanf 仅支持 &整数变量");
                    Input(Strip(addr.children[0]),guard); pattern+="%d";
                }
                fmt.erase(std::remove_if(fmt.begin(),fmt.end(),[](unsigned char c){return std::isspace(c);}),fmt.end());
                if (fmt!=pattern+"\"") n.Fail("scanf 只支持与变量数量一致的 %d");
                return;
            }
        }
        if (n.kind=="BinaryOperator" && (n.op==">>" || n.op=="<<")) {
            std::vector<const Node*> a;
            Chain(n,n.op,a);
            if (a.size()>=2 && n.op==">>" && Is(*a[0],"cin")) {
                for (std::size_t i=1;i<a.size();++i) Input(*a[i],guard);
                return;
            }
            if (n.op=="<<" && Is(*a[0],"cout") && (a.size()==2 ||
                (a.size()==3 && (Is(*a[2],"endl") || a[2]->text=="'\\n'" || a[2]->text=="\"\\n\"")))) {
                Output(n,Expr(*a[1],guard),guard); return;
            }
        }
        n.Fail("只支持简单 scanf / printf、cin / cout，输出单个整数");
    }
    // 返回尚未 return 的路径守卫。两侧路径都入模，不能固定为正常运行时的分支。
    Name Walk(const Node& n,Name guard) {
        auto& a=n.children;
        if (n.kind=="CompoundStmt") {
            for (auto& child:a) guard=Walk(child,guard);
        } else if (n.kind=="DeclStmt") {
            for (auto& v:a) {
                if (v.kind!="VarDecl" || v.children.size()>1) v.Fail("仅支持简单变量声明");
                Declare(v);
                if (!v.children.empty()) {
                    auto& cell=env.at(v.name);
                    Put(cell.bits,v,Expr(v.children[0],guard),guard,"初始化");
                    cell.valid=guard;
                    started=true;
                }
            }
        } else if (n.kind=="IfStmt" && (a.size()==2 || a.size()==3)) {
            started=true;
            auto c=Component(a[0],"判断",{Truth(Expr(a[0],guard))},guard)[0];
            auto yes=Walk(a[1],Both(guard,c)), no=Both(guard,Inv(c));
            if (a.size()==3) no=Walk(a[2],no);
            return Either(yes,no);
        } else if (n.kind=="BinaryOperator" && n.op=="=" && a.size()==2) {
            started=true;
            auto& cell=Lookup(Strip(a[0]));
            Put(cell.bits,n,Expr(a[1],guard),guard,"赋值");
            cell.valid=Either(cell.valid,guard);
        } else if (n.kind=="ReturnStmt" && a.size()==1) {
            if (m.stream) {
                if (Strip(a[0]).text!="0") n.Fail("输出模式只支持 return 0，不能同时返回另一个结果");
            } else Output(n,Expr(a[0],guard),guard);
            return zero;
        } else if (n.kind=="CallExpr" || (n.kind=="BinaryOperator" && (n.op=="<<" || n.op==">>"))) {
            IO(n,guard);
        } else if (n.kind!="NullStmt") n.Fail("第一版不支持此语句 "+n.kind+"，请使用赋值、条件和返回");
        return guard;
    }
    Model Run(const Node& fn,int width,const std::set<Name>& hard) {
        if (width!=8 && width!=16 && width!=32) fn.Fail("请选择 8、16 或 32 位");
        if (fn.type!="int" && fn.type!="bool") fn.Fail("返回类型须为 int 或 bool");
        m.width=width; m.function=fn.name; m.stream=HasOutput(fn);
        m.program.inputs={zero,one}; m.emitted=m.multiple=zero;
        m.output.resize(!m.stream && fn.type=="bool" ? 1 : width,zero);
        trusted=hard;
        for (auto& n:fn.children) {
            if (n.kind=="ParmDecl" && n.children.empty()) { Declare(n); Input(n,one); }
            else if (n.kind=="CompoundStmt") Walk(n,one);
            else n.Fail("仅支持普通参数和函数体");
        }
        if (m.emitted==zero) fn.Fail("缺少可到达的返回值或输出");
        if (m.params.size()>32) fn.Fail("最多支持 32 项输入");
        for (auto& id:trusted)
            if (std::none_of(m.locations.begin(),m.locations.end(),[&](const auto& loc){return loc.id==id;}))
                fn.Fail("可信语句已失效，请重新分析");
        // 算法1 第03–04行的接口。观测约束只指向独立出口，输出次数必须恰好为一。
        for (auto& v:m.output) v=GateOf(Op::Copy,{v});
        m.emitted=GateOf(Op::Copy,{m.emitted});
        m.multiple=GateOf(Op::Copy,{m.multiple});
        log<<"\n布尔 SSA（低位在前，K0=0，K1=1）\n";
        const char* labels[]={"COPY","NOT","AND","OR","XOR","MUX"};
        for (auto& g:m.program.gates) {
            log<<g.out<<" = "<<labels[static_cast<int>(g.op)];
            for (auto& input:g.args) log<<" "<<input;
            if (!g.component.empty()) log<<"   ["<<g.component<<"]";
            log<<"\n";
        }
        m.ssa=log.str();
        return std::move(m);
    }
};
void Assign(Values& dest,const Word& bits,std::int64_t x) {
    CheckRange(x,static_cast<int>(bits.size()));
    for (std::size_t i=0;i<bits.size();++i) dest[bits[i]]=((static_cast<std::uint64_t>(x)>>i)&1)!=0;
}
} // namespace

Model Lower(const Node& fn,int width,const std::set<Name>& trusted) {
    return Builder{}.Run(fn,width,trusted);
}
Observation MakeTest(const Model& m,const std::vector<std::int64_t>& row) {
    if (row.size()!=m.params.size()+1) throw std::invalid_argument("输入数量与程序不一致，最后一项为期望输出");
    Observation t;
    t.input={{zero,false},{one,true}};
    for (std::size_t i=0;i<m.params.size();++i) Assign(t.input,m.params[i].bits,row[i]);
    Assign(t.expected,m.output,row.back());
    t.expected[m.emitted]=true;
    t.expected[m.multiple]=false;
    for (auto& v:m.violations) t.expected[v.first]=false;
    return t;
}
// 正常模拟只从输入出发，期望输出绝不参与计算。
std::string Actual(const Model& m,const Observation& t) {
    auto val=t.input;
    for (auto& g:m.program.gates) {
        auto get=[&](int k){return val.at(g.args[k]);};
        bool x=get(0);
        switch(g.op) {
        case Op::Copy:break;
        case Op::Not:x=!x; break;
        case Op::And:x=x && get(1); break;
        case Op::Or:x=x || get(1); break;
        case Op::Xor:x=x!=get(1); break;
        case Op::Mux:x=x ? get(1) : get(2); break;
        }
        val.emplace(g.out,x);
    }
    for (auto& v:m.violations) if (val.at(v.first))
        throw std::invalid_argument("第 "+std::to_string(v.second)+" 行发生有符号溢出或读取了未初始化变量");
    if (!val.at(m.emitted)) return "无输出";
    if (val.at(m.multiple)) return "多次输出";
    std::int64_t x=0;
    for (std::size_t i=0;i<m.output.size();++i) if (val.at(m.output[i])) x|=std::int64_t{1}<<i;
    if (m.output.size()>1 && val.at(m.output.back())) x-=std::int64_t{1}<<m.width;
    return std::to_string(x);
}
} // namespace source
