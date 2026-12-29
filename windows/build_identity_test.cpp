#include "build_identity.hpp"
#include <iostream>
int main(){
    using cybtype::installed_build_id;
    if(installed_build_id(L"C:\\Program Files\\CybSpark\\CybTypePreview-52614904572-1-1\\x64\\CybTypeControl.exe")!=L"52614904572-1-1")return 1;
    if(installed_build_id(L"C:/Program Files/CybSpark/CybTypePreview-52614904572-1-2/x64/CybTypeControl.exe")!=L"52614904572-1-2")return 2;
    for(const auto path:{L"CybTypeControl.exe",L"C:\\scratch\\dist\\CybTypeControl.exe",
        L"C:\\User\\CybTypePreview-1-2-3\\x64\\CybTypeControl.exe",
        L"C:\\CybSpark\\CybTypePreview-1--3\\x64\\CybTypeControl.exe",
        L"C:\\CybSpark\\CybTypePreview-1-2-3-4\\x64\\CybTypeControl.exe",
        L"C:\\CybSpark\\CybTypePreview-1-2-3\\x86\\CybTypeControl.exe",
        L"C:\\CybSpark\\CybTypePreview-not-a-build\\x64\\CybTypeControl.exe",
        L"C:\\CybSpark\\CybTypePreview-1234567890123456789012345678901234567890-2-3\\x64\\CybTypeControl.exe",
        L"C:\\CybSpark\\CybTypePreview-1-2-3\\x64\\another.exe"})
        if(!installed_build_id(path).empty())return 3;
    std::cout<<"Build ID: exact versioned directory, distinct upgrade ID, malformed/local/foreign paths refused.\n";
}
