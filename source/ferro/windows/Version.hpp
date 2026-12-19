#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>

namespace win {
inline std::wstring versionExecutable(const std::filesystem::path& exe){
    DWORD reserve=0;
    const auto taille=GetFileVersionInfoSizeW(exe.c_str(),&reserve);
    if(!taille || taille>1024*1024)return {};
    std::vector<unsigned char> data(taille);
    if(!GetFileVersionInfoW(exe.c_str(),0,taille,data.data()))return {};
    void* brut=nullptr;UINT lu=0;
    if(!VerQueryValueW(data.data(),L"\\",&brut,&lu)||lu<sizeof(VS_FIXEDFILEINFO))return {};
    const auto& v=*static_cast<const VS_FIXEDFILEINFO*>(brut);
    if(v.dwSignature!=0xfeef04bd)return {};
    return std::to_wstring(HIWORD(v.dwProductVersionMS))+L"."+
        std::to_wstring(LOWORD(v.dwProductVersionMS))+L"."+
        std::to_wstring(HIWORD(v.dwProductVersionLS));
}
}
