#include "path_formats.h"
#include <cstdio>
#include <cstdlib>
int main() {
    unsigned ok=0;
    auto check = [&](bool valid, const char* label) {
        if (!valid) { std::printf("FAIL %s\n", label); std::exit(1); }
        ++ok;
    };
    using F=PathFormat;
    const std::string p=R"(\\?\E:\项目\A B.txt)";
    check(FormatOne(p,{},F::ForwardSlash)=="E:/项目/A B.txt","forward");
    check(FormatOne(p,{},F::EscapedBackslash)==R"(E:\\项目\\A B.txt)","escaped");
    check(FormatOne(p,{},F::Quoted)==R"("E:\项目\A B.txt")","quoted");
    check(FormatOne(p,{},F::GitBash)=="/e/项目/A B.txt","bash");
    check(FormatOne(p,{},F::Wsl)=="/mnt/e/项目/A B.txt","wsl");
    check(FormatOne(p,{},F::Native)==R"(E:\项目\A B.txt)","windows");
    check(FormatOne(p,{},F::FileName)=="A B.txt","name");
    check(FormatOne(R"(\\?\UNC\server\share\子目录)",{},F::Native)==R"(\\server\share\子目录)","UNC");
    check(FormatOne(R"(D:\)",{},F::Quoted)==R"("D:\\")","root quote");
    check(FormatOne("pulse:vfs:test",{},F::FileName).empty(),"skip virtual");
    check(FormatOne("pulse:device:test",{},F::Wsl)=="pulse:device:test","retain device");
    pulse::sdk::Selection sample{};
    sample.directory=R"(C:\项目)";
    check(BuildText(sample,F::ForwardSlash)=="C:/项目","background");
    sample.items.resize(2);
    sample.items[0].path=p;
    sample.items[1].path=R"(D:\图.png)";
    check(BuildText(sample,F::Wsl)=="/mnt/e/项目/A B.txt\r\n/mnt/d/图.png","multiselect");
    check(BuildText(sample,F::FileName)=="A B.txt\r\n图.png","basename");
    std::string deep(480,'z');
    check(FormatOne(R"(\\?\C:\)"+deep,{},F::Wsl)=="/mnt/c/"+deep,"long");
    std::printf("PASS %u format cases\n",ok);
}

