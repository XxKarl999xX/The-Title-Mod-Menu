#include "title_profile.hpp"
#include <array>
#include <cstdio>

int main() {
    std::array<unsigned char,4096> bytes{};
    IMAGE_DOS_HEADER dos{}; dos.e_magic=IMAGE_DOS_SIGNATURE; dos.e_lfanew=128;
    IMAGE_NT_HEADERS64 nt{};
    nt.Signature=IMAGE_NT_SIGNATURE;
    nt.FileHeader.Machine=IMAGE_FILE_MACHINE_AMD64;
    nt.FileHeader.SizeOfOptionalHeader=sizeof(IMAGE_OPTIONAL_HEADER64);
    nt.FileHeader.TimeDateStamp=title_profile::timestamp;
    nt.OptionalHeader.Magic=IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt.OptionalHeader.SizeOfImage=title_profile::imageSize;
    auto publish=[&] {
        std::memcpy(bytes.data(),&dos,sizeof(dos));
        std::memcpy(bytes.data()+128,&nt,sizeof(nt));
    };
    publish();
    int failures=0;
    auto check=[&](bool ok,const char* label) { if(!ok){++failures;std::printf("FAIL: %s\n",label);} };
    check(title_profile::matches(bytes.data(),bytes.size(),title_profile::imageSize),"supported image");
    check(!title_profile::matches(bytes.data(),200,title_profile::imageSize),"truncated header");
    check(!title_profile::matches(bytes.data(),bytes.size(),1234),"wrong mapped size");
    nt.FileHeader.TimeDateStamp++;publish();
    check(!title_profile::matches(bytes.data(),bytes.size(),title_profile::imageSize),"other build");
    nt.FileHeader.TimeDateStamp--;nt.FileHeader.Machine=IMAGE_FILE_MACHINE_I386;publish();
    check(!title_profile::matches(bytes.data(),bytes.size(),title_profile::imageSize),"other architecture");
    nt.FileHeader.Machine=IMAGE_FILE_MACHINE_AMD64;dos.e_lfanew=-1;publish();
    check(!title_profile::matches(bytes.data(),bytes.size(),title_profile::imageSize),"negative header offset");
    dos.e_lfanew=4090;publish();
    check(!title_profile::matches(bytes.data(),bytes.size(),title_profile::imageSize),"out-of-bounds offset");
    std::puts(failures?"FAIL":"PASS: The Title image identity and malformed-header rejection");
    return failures?1:0;
}
