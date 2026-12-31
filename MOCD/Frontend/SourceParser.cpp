#include "Source.h"
#include <clang-c/Index.h>
#include <algorithm>
#include <memory>
#include <sstream>

namespace source {
namespace {
std::string String(CXString s) {
    const auto p = clang_getCString(s);
    std::string r = p ? p : "";
    clang_disposeString(s);
    return r;
}
std::vector<CXCursor> Children(CXCursor cursor) {
    std::vector<CXCursor> out;
    clang_visitChildren(cursor, [](CXCursor c, CXCursor, CXClientData p) {
        static_cast<std::vector<CXCursor>*>(p)->push_back(c);
        return CXChildVisit_Continue;
    }, &out);
    return out;
}

struct Document {
    std::string original, input;
    unsigned prefix = 0;
    CXIndex index = nullptr;
    CXTranslationUnit unit = nullptr;
    ~Document() {
        if (unit) clang_disposeTranslationUnit(unit);
        if (index) clang_disposeIndex(index);
    }
    // 只提供白名单标准输入输出的语法外壳。保留行号，不访问源文件引用的本地头文件。
    void Prepare(bool cpp) {
        auto body = original;
        bool hasBool = false;
        unsigned line = 1;
        for (std::size_t i=0; i<body.size(); ++line) {
            auto j = body.find('\n',i);
            if (j == std::string::npos) j=body.size();
            auto part=body.substr(i,j-i);
            auto error=[&](const std::string& why){
                throw std::invalid_argument("第 "+std::to_string(line)+" 行："+why);
            };
            if (!part.empty() && part.back()=='\\') error("暂不支持反斜杠续行");
            if (part.find("%:")!=std::string::npos || part.find("?" "?=")!=std::string::npos)
                error("不支持预处理替代标记");
            if (part.find('#')!=std::string::npos) {
                const auto comment=part.find("//");
                if (comment!=std::string::npos) {
                    // 注释中的 # 也不能成为新的预处理指令。
                    if (part.find('#',comment)!=std::string::npos && part.find_first_not_of(" \t")!=comment)
                        error("请将含 # 的注释放在独立行");
                    part.resize(comment);
                }
                part.erase(std::remove_if(part.begin(),part.end(),[](char ch){
                    return ch==' '||ch=='\t'||ch=='\r';
                }),part.end());
                if (part.find('#')!=std::string::npos) {
                    if (part=="#include<stdbool.h>") hasBool=true;
                    else if (part!="#include<stdio.h>" && ( !cpp ||
                        (part!="#include<iostream>" && part!="#include<cstdio>" && part!="#include<bits/stdc++.h>")))
                        error("第一版仅支持常用标准输入输出头文件与 stdbool.h，不展开宏或自定义头文件");
                    std::fill(body.begin()+i,body.begin()+j,' ');
                }
            }
            i=j+1;
        }
        // cout << "\n" 用等长字符常量占位。源位置和返回给界面的原始代码保持不变。
        if (cpp) {
            for (std::size_t i=0;(i=body.find("\"\\n\"",i))!=std::string::npos;i+=4) {
                auto j=body.find_last_not_of(" \t\r\n",i ? i-1 : 0);
                if (j!=std::string::npos && j>0 && body.substr(j-1,2)=="<<")
                    body[i]=body[i+3]='\'';
            }
        }
        // 流表达式按 AST 的左右子节点识别，绝不执行用户的输入输出调用。
        input="int scanf(const char*, ...); int printf(const char*, ...); ";
        if (cpp) input+="namespace std { extern int cin, cout, endl; using ::scanf; using ::printf; }";
        else if (hasBool) input+="typedef _Bool bool; enum {false=0,true=1};";
        input+='\n';
        prefix=static_cast<unsigned>(input.size());
        input+=body;
    }
    unsigned Offset(CXSourceLocation at, unsigned* line=nullptr) const {
        unsigned off=0;
        clang_getSpellingLocation(at,nullptr,line,nullptr,&off);
        if (line && *line) --*line;
        return off;
    }
    Node Convert(CXCursor c, int depth=0) const {
        Node n;
        const auto range=clang_getCursorExtent(c);
        const auto first=Offset(clang_getRangeStart(range),&n.line);
        const auto last=Offset(clang_getRangeEnd(range));
        if (first<prefix || last<first || last>input.size()) n.Fail("源位置不在当前函数内");
        if (depth>128) n.Fail("表达式嵌套超过 128 层");
        n.begin=first-prefix; n.end=last-prefix;
        n.text=original.substr(n.begin,n.end-n.begin);
        n.kind=String(clang_getCursorKindSpelling(c.kind));
        n.name=String(clang_getCursorSpelling(c));
        CXType t=c.kind==CXCursor_FunctionDecl ? clang_getCursorResultType(c):clang_getCursorType(c);
        t=clang_getCanonicalType(t);
        n.type=t.kind==CXType_Bool ? "bool" : t.kind==CXType_Int ? "int" : String(clang_getTypeSpelling(t));
        if (c.kind==CXCursor_BinaryOperator || c.kind==CXCursor_CompoundAssignOperator)
            n.op=String(clang_getBinaryOperatorKindSpelling(clang_getCursorBinaryOperatorKind(c)));
        if (c.kind==CXCursor_UnaryOperator)
            n.op=String(clang_getUnaryOperatorKindSpelling(clang_getCursorUnaryOperatorKind(c)));
        if (c.kind==CXCursor_VarDecl && clang_Cursor_getStorageClass(c)!=CX_SC_None &&
            clang_Cursor_getStorageClass(c)!=CX_SC_Auto) n.Fail("仅支持普通局部变量");
        if (c.kind==CXCursor_IntegerLiteral) {
            auto v=clang_Cursor_Evaluate(c);
            if (!v) n.Fail("无法识别整数常量");
            n.name=std::to_string(clang_EvalResult_getAsLongLong(v));
            clang_EvalResult_dispose(v);
        }
        for (auto child:Children(c)) if (child.kind!=CXCursor_TypeRef)
            n.children.push_back(Convert(child,depth+1));
        return n;
    }
};
} // namespace

Node Parse(const std::string& code, bool cpp) {
    if (code.empty() || code.size()>65536 || code.find('\0')!=std::string::npos)
        throw std::invalid_argument("源代码须为非空文本，最多 64 KiB");
    Document d;
    d.original=code; d.Prepare(cpp);
    const char* path=cpp ? "diagnose.cpp" : "diagnose.c";
    const char* args[]={cpp?"-std=c++17":"-std=c17","-nostdinc","-fno-builtin","-fsyntax-only",
                       "-Werror=return-type","-Werror=implicit-function-declaration","-Wno-unused-value"};
    d.index=clang_createIndex(1,0);
    CXUnsavedFile file{path,d.input.c_str(),static_cast<unsigned long>(d.input.size())};
    if (!d.index || clang_parseTranslationUnit2(d.index,path,args,static_cast<int>(std::size(args)),
        &file,1,CXTranslationUnit_None,&d.unit)!=CXError_Success)
        throw std::runtime_error("Clang 无法解析当前文件");
    for (unsigned j=0;j<clang_getNumDiagnostics(d.unit);++j) {
        CXDiagnostic diag=clang_getDiagnostic(d.unit,j);
        const auto level=clang_getDiagnosticSeverity(diag);
        unsigned line=0;
        d.Offset(clang_getDiagnosticLocation(diag),&line);
        const auto message=String(clang_getDiagnosticSpelling(diag));
        clang_disposeDiagnostic(diag);
        if (level>=CXDiagnostic_Error)
            throw std::invalid_argument("第 "+std::to_string(line)+" 行，Clang："+message);
    }
    Node fn;
    for (auto c:Children(clang_getTranslationUnitCursor(d.unit))) {
        if (d.Offset(clang_getCursorLocation(c))<d.prefix) continue;
        if (c.kind==CXCursor_UsingDirective || c.kind==CXCursor_UsingDeclaration) continue;
        Node n=d.Convert(c);
        if (c.kind!=CXCursor_FunctionDecl || !clang_isCursorDefinition(c))
            n.Fail("请只保留一个可诊断函数，暂不支持全局声明或自定义类型");
        if (!fn.name.empty()) n.Fail("每次导入一个函数；请单独粘贴需要诊断的函数");
        if (clang_Cursor_isVariadic(c)) n.Fail("不支持可变参数函数");
        fn=std::move(n);
    }
    if (fn.name.empty()) throw std::invalid_argument("未发现 int 或 bool 函数定义");
    return fn;
}
} // namespace source
