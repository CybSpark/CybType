#pragma once
#include <string_view>
namespace cybtype {
// A display-only build identifier from the installer's own versioned folder.
// It is not a signature, module load check, or permission to trust a path.
// Never return a full path or a user-specific directory name.
inline std::wstring_view installed_build_id(std::wstring_view path) noexcept {
    const auto pop = [](std::wstring_view& rest) -> std::wstring_view {
        const auto pos=rest.find_last_of(L"\\/");
        if(pos==std::wstring_view::npos){const auto last=rest;rest={};return last;}
        const auto last=rest.substr(pos+1);rest=rest.substr(0,pos);return last;
    };
    if(pop(path)!=L"CybTypeControl.exe" || pop(path)!=L"x64")return {};
    const auto folder=pop(path);
    if(pop(path)!=L"CybSpark")return {};
    constexpr std::wstring_view prefix=L"CybTypePreview-";
    if(folder.size()<=prefix.size()||folder.substr(0,prefix.size())!=prefix)return {};
    const auto id=folder.substr(prefix.size());
    if(id.size()<5 || id.size()>40)return {};
    unsigned separators=0,digits=0;
    for(const auto ch:id){
        if(ch>=L'0'&&ch<=L'9')++digits;
        else if(ch==L'-'&&digits){++separators;digits=0;}
        else return {};
    }
    return separators==2&&digits?id:std::wstring_view{};
}
}
