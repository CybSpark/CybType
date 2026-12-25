#pragma once
#include "word_scope.hpp"
#include <string_view>
#include <string>
namespace cybtype {
// Native Word writes are confined to the exact, equal-length fresh word
// immediately before the confirmed space. No other document range is editable.
inline unsigned word_native_alphabet(std::wstring_view word) noexcept {
 unsigned result=0;
 for(wchar_t c:word){
   unsigned a=((c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z'))?1:
     ((c>=L'\u0410'&&c<=L'\u044f')||c==L'\u0401'||c==L'\u0451')?2:0;
   if(!a||(result&&result!=a))return 0;
   result=a;
 }
 return result;
}
inline bool word_native_pair(std::wstring_view before,std::wstring_view after) noexcept {
 if(before.size()<3||before.size()>41||before.size()!=after.size()||
    before.back()!=L' '||after.back()!=L' '||before==after)return false;
 const auto a=word_native_alphabet(before.substr(0,before.size()-1));
 const auto b=word_native_alphabet(after.substr(0,after.size()-1));
 return a&&b&&a!=b;
}
inline bool word_invoke_method(IDispatch* object,const wchar_t* name,VARIANT* args,UINT count) noexcept {
 if(!object)return false;
 DISPID id=DISPID_UNKNOWN;LPOLESTR member=const_cast<LPOLESTR>(name);
 if(object->GetIDsOfNames(IID_NULL,&member,1,LOCALE_USER_DEFAULT,&id)!=S_OK)return false;
 DISPPARAMS params{};params.rgvarg=args;params.cArgs=count;
 EXCEPINFO ex{};UINT error=0;WordVariant result;
 const HRESULT hr=object->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_METHOD,&params,&result.value,&ex,&error);
 SysFreeString(ex.bstrSource);SysFreeString(ex.bstrDescription);SysFreeString(ex.bstrHelpFile);
 return hr==S_OK;
}
inline bool word_set_range(IDispatch* range,long start,long end) noexcept {
 if(start<0||end<start)return false;
 VARIANT args[2]{};args[0].vt=VT_I4;args[0].lVal=end;args[1].vt=VT_I4;args[1].lVal=start;
 return word_invoke_method(range,L"SetRange",args,2);
}
inline bool word_range_equals(IDispatch* range,std::wstring_view expected) noexcept {
 WordVariant r;
 return word_get(range,L"Text",r)&&r.value.vt==VT_BSTR&&r.value.bstrVal&&
  SysStringLen(r.value.bstrVal)==expected.size()&&
  std::wstring_view(r.value.bstrVal,expected.size())==expected;
}
inline bool word_put_text(IDispatch* range,std::wstring_view replacement) noexcept {
 DISPID id=DISPID_UNKNOWN;LPOLESTR member=const_cast<LPOLESTR>(L"Text");
 if(!range||range->GetIDsOfNames(IID_NULL,&member,1,LOCALE_USER_DEFAULT,&id)!=S_OK)return false;
 WordVariant value;
 value.value.vt=VT_BSTR;
 value.value.bstrVal=SysAllocStringLen(replacement.data(),static_cast<UINT>(replacement.size()));
 if(!value.value.bstrVal)return false;
 DISPID named=DISPID_PROPERTYPUT;DISPPARAMS params{};params.rgvarg=&value.value;params.cArgs=1;
 params.rgdispidNamedArgs=&named;params.cNamedArgs=1;
 EXCEPINFO ex{};UINT error=0;
 const HRESULT hr=range->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_PROPERTYPUT,&params,nullptr,&ex,&error);
 SysFreeString(ex.bstrSource);SysFreeString(ex.bstrDescription);SysFreeString(ex.bstrHelpFile);
 return hr==S_OK;
}
inline bool word_uniform_font(IDispatch* range) noexcept {
 WordDispatch font;
 if(!word_object(range,L"Font",font))return false;
 // Word returns wdUndefined (9999999) for mixed numeric font attributes.
 // Conservative preview: unknown, mixed, or unavailable properties refuse.
 for(const wchar_t* name:{L"Bold",L"Italic",L"Underline",L"StrikeThrough",L"DoubleStrikeThrough",
                           L"Hidden",L"Subscript",L"Superscript",L"SmallCaps",L"AllCaps",L"Color"}){
   long value=9999999;
   if(!word_long(font.Get(),name,value)||value==9999999)return false;
 }
 WordVariant family,size;
 return word_get(font.Get(),L"Name",family)&&family.value.vt==VT_BSTR&&family.value.bstrVal&&
   SysStringLen(family.value.bstrVal)>0&&word_get(font.Get(),L"Size",size)&&size.value.vt==VT_R4&&
   size.value.fltVal>0&&size.value.fltVal<1000;
}
template<class StillCurrent>
bool word_native_replace(HWND focus,HWND root,IDispatch* expectedDoc,long expectedPos,std::wstring_view before,std::wstring_view after,StillCurrent still_current) {
 if(!expectedDoc||expectedPos<0||!word_native_pair(before,after)||word_metadata_busy||!focus||!root||
    GetFocus()!=focus||GetForegroundWindow()!=root||!still_current())return false;
 const ULONGLONG started=GetTickCount64();
 WordProbeGuard guard;
 WordDispatch window,doc,selection,caret,range,rangeDoc,checkSelection,checkRange,checkDoc;
 WordEvidence evidence;WordDispatch verifiedDoc;long verifiedPos=-1;
 if(AccessibleObjectFromWindow(focus,OBJID_NATIVEOM,IID_IDispatch,
           reinterpret_cast<void**>(window.GetAddressOf()))!=S_OK||!window||
    !word_document_metadata(window.Get(),root,evidence,&verifiedDoc,&verifiedPos)||
    !word_same_identity(expectedDoc,verifiedDoc.Get())||verifiedPos!=expectedPos)return false;
 long pos=-1,end=-2;
 if(!word_object(window.Get(),L"Document",doc)||!word_same_identity(doc.Get(),expectedDoc)||!word_object(window.Get(),L"Selection",selection)||
    !word_object(selection.Get(),L"Range",caret)||!word_long(caret.Get(),L"Start",pos)||
    !word_long(caret.Get(),L"End",end)||pos!=end||pos!=expectedPos||pos<static_cast<long>(before.size())||
    !word_object(caret.Get(),L"Duplicate",range)||!word_object(range.Get(),L"Document",rangeDoc)||
    !word_same_identity(doc.Get(),rangeDoc.Get()))return false;
 const long start=pos-static_cast<long>(before.size());
 if(!word_set_range(range.Get(),start,pos)||!word_range_equals(range.Get(),before))return false;
 if(!word_set_range(range.Get(),start,pos-1)||!word_range_equals(range.Get(),before.substr(0,before.size()-1)))return false;
 // Reconfirm identical document, collapsed caret and every restriction after
 // inspecting the exact target. No stale focus, policy or candidate allowed.
 long checkStart=-1,checkEnd=-2,targetStart=-1,targetEnd=-2;
 if(!word_document_metadata(window.Get(),root,evidence,&verifiedDoc,&verifiedPos)||
    !word_same_identity(expectedDoc,verifiedDoc.Get())||verifiedPos!=expectedPos||
    !word_object(window.Get(),L"Selection",checkSelection)||!word_object(checkSelection.Get(),L"Range",checkRange)||
    !word_object(checkRange.Get(),L"Document",checkDoc)||!word_same_identity(doc.Get(),checkDoc.Get())||
    !word_long(checkRange.Get(),L"Start",checkStart)||!word_long(checkRange.Get(),L"End",checkEnd)||
    checkStart!=pos||checkEnd!=pos||!word_long(range.Get(),L"Start",targetStart)||
    !word_long(range.Get(),L"End",targetEnd)||targetStart!=start||targetEnd!=pos-1||
    !word_range_equals(range.Get(),before.substr(0,before.size()-1))||!word_uniform_font(range.Get())||
    GetTickCount64()-started>100||GetFocus()!=focus||GetForegroundWindow()!=root||
    !still_current())return false;
 return word_put_text(range.Get(),after.substr(0,after.size()-1));
}
}
