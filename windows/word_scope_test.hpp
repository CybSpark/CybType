#pragma once
#include "word_scope.hpp"
#include <vector>
#include <cwchar>
#include <cstdlib>
#include <string>
#include <functional>
namespace cybtype::test {
// A deliberately tiny IDispatch fixture: only the exact property-get names
// used by the adapter are implemented. It never represents a real document.
struct WordFake final:IDispatch {
 struct Entry { const wchar_t* name; VARTYPE type; long number; IDispatch* dispatch; const wchar_t* string=nullptr; float real=0; };
 ULONG refs=1;
 std::vector<Entry> entries;
 long fieldCode=0,fieldResult=0,contentControl=0;
 bool infoAsBool=true,failInfo=false,unexpected=false;
 std::wstring* rangeText=nullptr;
 bool failSetRange=false,failPut=false;
 unsigned setRanges=0,puts=0;
 std::function<void()> onSetRange;
 void bstr(const wchar_t* n,const wchar_t* v){entries.push_back({n,VT_BSTR,0,nullptr,v});}
 void real(const wchar_t* n,float v){entries.push_back({n,VT_R4,0,nullptr,nullptr,v});}
 void integer(const wchar_t* n,long v){entries.push_back({n,VT_I4,v,nullptr});}
 void boolean(const wchar_t* n,bool v){entries.push_back({n,VT_BOOL,v?-1L:0L,nullptr});}
 void object(const wchar_t* n,IDispatch* v){entries.push_back({n,VT_DISPATCH,0,v});}
 Entry& property(const wchar_t* n){for(auto& x:entries)if(std::wcscmp(x.name,n)==0)return x;std::abort();}
 STDMETHODIMP QueryInterface(REFIID id,void** out)override{
   if(!out)return E_POINTER;*out=nullptr;
   if(id!=IID_IUnknown&&id!=IID_IDispatch)return E_NOINTERFACE;
   *out=static_cast<IDispatch*>(this);AddRef();return S_OK;
 }
 STDMETHODIMP_(ULONG) AddRef()override{return ++refs;}
 STDMETHODIMP_(ULONG) Release()override{return --refs;} // stack fixture lifetime
 STDMETHODIMP GetTypeInfoCount(UINT* n)override{if(n)*n=0;return S_OK;}
 STDMETHODIMP GetTypeInfo(UINT,LCID,ITypeInfo**)override{return E_NOTIMPL;}
 STDMETHODIMP GetIDsOfNames(REFIID,LPOLESTR* names,UINT count,LCID,DISPID* ids)override{
   if(count!=1||!names||!ids)return E_INVALIDARG;
   if(std::wcscmp(names[0],L"Information")==0){*ids=1000;return S_OK;}
   if(rangeText&&std::wcscmp(names[0],L"SetRange")==0){*ids=1001;return S_OK;}
   if(rangeText&&std::wcscmp(names[0],L"Text")==0){*ids=1002;return S_OK;}
   for(size_t i=0;i<entries.size();++i)if(std::wcscmp(entries[i].name,names[0])==0){
     *ids=static_cast<DISPID>(i+1);return S_OK;
   }
   unexpected=true;return DISP_E_UNKNOWNNAME;
 }
 STDMETHODIMP Invoke(DISPID id,REFIID,LCID,WORD flags,DISPPARAMS* args,VARIANT* result,EXCEPINFO*,UINT*)override{
   if(rangeText&&id==1001){
     if(flags!=DISPATCH_METHOD||!args||args->cArgs!=2||
        args->rgvarg[0].vt!=VT_I4||args->rgvarg[1].vt!=VT_I4){unexpected=true;return E_INVALIDARG;}
     if(failSetRange)return E_FAIL;
     const long start=args->rgvarg[1].lVal,end=args->rgvarg[0].lVal;
     if(start<0||end<start||static_cast<size_t>(end)>rangeText->size())return E_INVALIDARG;
     property(L"Start").number=start;property(L"End").number=end;
     ++setRanges;if(onSetRange)onSetRange();
     if(result)VariantInit(result);
     return S_OK;
   }
   if(rangeText&&id==1002){
     const long start=property(L"Start").number,end=property(L"End").number;
     if(start<0||end<start||static_cast<size_t>(end)>rangeText->size())return E_INVALIDARG;
     if(flags==DISPATCH_PROPERTYGET&&args&&args->cArgs==0&&result){
       VariantInit(result);result->vt=VT_BSTR;
       result->bstrVal=SysAllocStringLen(rangeText->data()+start,static_cast<UINT>(end-start));
       return result->bstrVal?S_OK:E_OUTOFMEMORY;
     }
     if(flags==DISPATCH_PROPERTYPUT&&args&&args->cArgs==1&&args->cNamedArgs==1&&
        args->rgdispidNamedArgs&&*args->rgdispidNamedArgs==DISPID_PROPERTYPUT&&
        args->rgvarg[0].vt==VT_BSTR&&args->rgvarg[0].bstrVal&&!result){
       if(failPut)return E_FAIL;
       auto val=args->rgvarg[0].bstrVal;
       rangeText->replace(static_cast<size_t>(start),static_cast<size_t>(end-start),val,SysStringLen(val));
       ++puts;return S_OK;
     }
     unexpected=true;return E_INVALIDARG;
   }
   if(flags!=DISPATCH_PROPERTYGET||!args||!result){unexpected=true;return E_INVALIDARG;}
   VariantInit(result);
   if(id==1000){
     if(failInfo)return E_FAIL;
     if(args->cArgs!=1||args->rgvarg[0].vt!=VT_I4){unexpected=true;return DISP_E_TYPEMISMATCH;}
     switch(args->rgvarg[0].lVal){
     case 44:result->lVal=fieldCode;break;
     case 45:result->lVal=fieldResult;break;
     case 46:result->lVal=contentControl;break;
     default:unexpected=true;return DISP_E_MEMBERNOTFOUND;
     }
     if(infoAsBool){const auto value=result->lVal;result->vt=VT_BOOL;result->boolVal=value?VARIANT_TRUE:VARIANT_FALSE;}
     else result->vt=VT_I4;
     return S_OK;
   }
   if(id<1||static_cast<size_t>(id)>entries.size()||args->cArgs){unexpected=true;return DISP_E_MEMBERNOTFOUND;}
   const auto& x=entries[static_cast<size_t>(id)-1];result->vt=x.type;
   if(x.type==VT_DISPATCH){result->pdispVal=x.dispatch;if(x.dispatch)x.dispatch->AddRef();}
   else if(x.type==VT_I4)result->lVal=x.number;
   else if(x.type==VT_BOOL)result->boolVal=static_cast<VARIANT_BOOL>(x.number);
   else if(x.type==VT_BSTR){result->bstrVal=SysAllocString(x.string);if(x.string&&!result->bstrVal)return E_OUTOFMEMORY;}
   else if(x.type==VT_R4)result->fltVal=x.real;
   return S_OK;
 }
};
inline bool test_word_native_model(){
 WordFake win,doc,foreignDoc,selection,range,app,permission,fields,forms,controls,views;
 HWND hwnd=reinterpret_cast<HWND>(static_cast<ULONG_PTR>(0x1234));
 win.integer(L"Hwnd",0x1234);win.object(L"Document",&doc);win.object(L"Selection",&selection);
 win.object(L"Application",&app);doc.boolean(L"ReadOnly",false);doc.boolean(L"Final",false);
 doc.integer(L"ProtectionType",-1);doc.object(L"Permission",&permission);permission.boolean(L"Enabled",false);
 selection.object(L"Range",&range);selection.integer(L"StoryType",1);selection.integer(L"Type",1);
 range.object(L"Document",&doc);range.integer(L"StoryType",1);range.integer(L"Start",0);range.integer(L"End",0);
 doc.object(L"Fields",&fields);doc.object(L"FormFields",&forms);doc.object(L"ContentControls",&controls);
 app.object(L"ProtectedViewWindows",&views);
 for(auto* c:{&fields,&forms,&controls,&views})c->integer(L"Count",0);
 WordEvidence e;
 auto allowed=[&](){return word_document_metadata(&win,hwnd,e);};
 if(!allowed()||word_evidence_failure(e)!=WordProbeFailure::None)return false;
 {WordDispatch verified;long pos=-1;
  if(!word_document_metadata(&win,hwnd,e,&verified,&pos)||verified.Get()!=&doc||pos!=0)return false;
  doc.property(L"ReadOnly").number=-1;
  if(word_document_metadata(&win,hwnd,e,&verified,&pos)||verified||pos!=-1)return false;
  doc.property(L"ReadOnly").number=0;
 }
 range.infoAsBool=false;if(!allowed())return false;
 range.infoAsBool=true;
 for(auto* c:{&fields,&forms,&controls,&views}){
   c->property(L"Count").number=1;if(allowed())return false;
   c->property(L"Count").number=-1;if(allowed())return false;
   c->property(L"Count").number=0;
 }
 for(auto* f:{&range.fieldCode,&range.fieldResult,&range.contentControl}){
   *f=-1;if(allowed())return false;*f=0;
 }
 range.failInfo=true;if(allowed()||word_evidence_failure(e)!=WordProbeFailure::Policy)return false;range.failInfo=false;
 doc.property(L"ProtectionType").number=3;if(allowed()||word_evidence_failure(e)!=WordProbeFailure::Policy)return false;doc.property(L"ProtectionType").number=-1;
 doc.property(L"ReadOnly").number=-1;if(allowed())return false;doc.property(L"ReadOnly").number=0;
 doc.property(L"Final").number=-1;if(allowed())return false;doc.property(L"Final").number=0;
 permission.property(L"Enabled").number=-1;if(allowed())return false;permission.property(L"Enabled").number=0;
 selection.property(L"Type").number=2;if(allowed())return false;selection.property(L"Type").number=1;
 selection.property(L"StoryType").number=2;if(allowed())return false;selection.property(L"StoryType").number=1;
 range.property(L"StoryType").number=2;if(allowed())return false;range.property(L"StoryType").number=1;
 range.property(L"End").number=1;if(allowed())return false;range.property(L"End").number=0;
 range.property(L"Document").dispatch=&foreignDoc;if(allowed()||word_evidence_failure(e)!=WordProbeFailure::Identity)return false;range.property(L"Document").dispatch=&doc;
 win.property(L"Hwnd").number=0x5678;if(allowed()||word_evidence_failure(e)!=WordProbeFailure::Identity)return false;win.property(L"Hwnd").number=0x1234;
 permission.property(L"Enabled").type=VT_EMPTY;if(allowed())return false;permission.property(L"Enabled").type=VT_BOOL;
 if(!allowed())return false;
 for(auto* f:{&win,&doc,&foreignDoc,&selection,&range,&app,&permission,&fields,&forms,&controls,&views})
   if(f->unexpected||f->refs!=1)return false;
 return true;
}
}
