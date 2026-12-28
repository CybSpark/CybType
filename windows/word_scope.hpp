#pragma once
#include <windows.h>
#include <oleacc.h>
#include <oleauto.h>
#include <wrl/client.h>
#include <initializer_list>

namespace cybtype {
// Positive alternate evidence for a Word main-story insertion point when
// Word does not expose InputScope. No text, filename, content, document list,
// password, or metadata beyond the fixed booleans/integers is retrieved.
struct WordEvidence {
 bool exact_window=false, same_document=false, writable=false, ordinary_story=false,
      insertion_point=false, collapsed=false, no_field_code=false,
      no_field_result=false, no_content_control=false, no_protection=false,
      no_protected_view=false, not_final=false, no_restricted_permission=false;
 long fields=-1, form_fields=-1, controls=-1;
};
inline bool word_evidence_allowed(const WordEvidence& e) noexcept {
 return e.exact_window&&e.same_document&&e.writable&&e.ordinary_story&&e.insertion_point&&e.collapsed&&
   e.no_field_code&&e.no_field_result&&e.no_content_control&&e.no_protection&&e.no_protected_view&&
   e.not_final&&e.no_restricted_permission&&e.fields==0&&e.form_fields==0&&e.controls==0;
}
inline thread_local bool word_metadata_busy=false;
struct WordProbeGuard {
 WordProbeGuard(){word_metadata_busy=true;}
 ~WordProbeGuard(){word_metadata_busy=false;}
 WordProbeGuard(const WordProbeGuard&)=delete;
 WordProbeGuard& operator=(const WordProbeGuard&)=delete;
};
using WordDispatch=Microsoft::WRL::ComPtr<IDispatch>;
struct WordVariant {
 VARIANT value{};
 WordVariant(){VariantInit(&value);}
 ~WordVariant(){VariantClear(&value);}
 WordVariant(const WordVariant&)=delete;
 WordVariant& operator=(const WordVariant&)=delete;
};
inline bool word_get(IDispatch* object,const wchar_t* name,WordVariant& result,VARIANT* arg=nullptr) noexcept {
 if(!object)return false;
 DISPID id=DISPID_UNKNOWN;LPOLESTR member=const_cast<LPOLESTR>(name);
 if(object->GetIDsOfNames(IID_NULL,&member,1,LOCALE_USER_DEFAULT,&id)!=S_OK)return false;
 DISPPARAMS params{};params.rgvarg=arg;params.cArgs=arg?1u:0u;
 EXCEPINFO ex{};UINT error=0;
 const HRESULT hr=object->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_PROPERTYGET,
                                  &params,&result.value,&ex,&error);
 // Do not call a deferred exception fill callback or inspect messages.
 SysFreeString(ex.bstrSource);SysFreeString(ex.bstrDescription);SysFreeString(ex.bstrHelpFile);
 return hr==S_OK;
}
inline bool word_object(IDispatch* object,const wchar_t* name,WordDispatch& out) noexcept {
 WordVariant result;
 if(!word_get(object,name,result)||result.value.vt!=VT_DISPATCH||!result.value.pdispVal)return false;
 out=result.value.pdispVal;return true;
}
inline bool word_long(IDispatch* object,const wchar_t* name,long& value) noexcept {
 WordVariant result;
 if(!word_get(object,name,result)||result.value.vt!=VT_I4)return false;
 value=result.value.lVal;return true;
}
inline bool word_false(IDispatch* object,const wchar_t* name) noexcept {
 WordVariant result;
 return word_get(object,name,result)&&result.value.vt==VT_BOOL&&result.value.boolVal==VARIANT_FALSE;
}
inline bool word_info_false(IDispatch* range,long which) noexcept {
 WordVariant arg,result;
 arg.value.vt=VT_I4;arg.value.lVal=which;
 return word_get(range,L"Information",result,&arg.value)&&
   ((result.value.vt==VT_BOOL&&result.value.boolVal==VARIANT_FALSE)||
    (result.value.vt==VT_I4&&result.value.lVal==0));
}
inline bool word_count(IDispatch* object,const wchar_t* collection,long& result) noexcept {
 WordDispatch c;
 return word_object(object,collection,c)&&word_long(c.Get(),L"Count",result);
}
inline bool word_same_identity(IDispatch* a,IDispatch* b) noexcept {
 Microsoft::WRL::ComPtr<IUnknown> x,y;
 return a&&b&&a->QueryInterface(IID_PPV_ARGS(x.GetAddressOf()))==S_OK&&
   b->QueryInterface(IID_PPV_ARGS(y.GetAddressOf()))==S_OK&&x&&y&&x.Get()==y.Get();
}
inline bool word_document_metadata(IDispatch* window,HWND expectedRoot,WordEvidence& e,
                                   WordDispatch* verifiedDoc=nullptr,long* verifiedPos=nullptr) noexcept {
 e={};
 if(verifiedDoc)verifiedDoc->Reset();
 if(verifiedPos)*verifiedPos=-1;
 long hwnd=0,protection=0,story=0,rangeStory=0,type=0,start=-1,end=-2,protectedCount=-1;
 WordDispatch doc,selection,range,rangeDoc,app,permission;
 if(!word_long(window,L"Hwnd",hwnd)||!hwnd||
    reinterpret_cast<HWND>(static_cast<ULONG_PTR>(static_cast<ULONG>(hwnd)))!=expectedRoot)return false;
 e.exact_window=true;
 if(!word_object(window,L"Document",doc)||!word_object(window,L"Selection",selection)||
    !word_object(selection.Get(),L"Range",range)||!word_object(range.Get(),L"Document",rangeDoc)||
    !word_same_identity(doc.Get(),rangeDoc.Get()))return false;
 e.same_document=true;
 e.writable=word_false(doc.Get(),L"ReadOnly");
 e.not_final=word_false(doc.Get(),L"Final");
 e.no_protection=word_long(doc.Get(),L"ProtectionType",protection)&&protection==-1; // wdNoProtection
 // Fail closed on unsupported or active information-rights restrictions.
 e.no_restricted_permission=word_object(doc.Get(),L"Permission",permission)&&word_false(permission.Get(),L"Enabled");
 e.ordinary_story=word_long(selection.Get(),L"StoryType",story)&&story==1&&
   word_long(range.Get(),L"StoryType",rangeStory)&&rangeStory==1; // wdMainTextStory
 e.insertion_point=word_long(selection.Get(),L"Type",type)&&type==1; // wdSelectionIP
 e.collapsed=word_long(range.Get(),L"Start",start)&&word_long(range.Get(),L"End",end)&&start>=0&&start==end;
 e.no_field_code=word_info_false(range.Get(),44); // wdInFieldCode
 e.no_field_result=word_info_false(range.Get(),45); // wdInFieldResult
 e.no_content_control=word_info_false(range.Get(),46); // wdInContentControl
 // First preview intentionally rejects documents containing any of these;
 // counting does not enumerate controls or retrieve their content.
 if(!word_count(doc.Get(),L"Fields",e.fields)||!word_count(doc.Get(),L"FormFields",e.form_fields)||
    !word_count(doc.Get(),L"ContentControls",e.controls))return false;
 e.no_protected_view=word_object(window,L"Application",app)&&
   word_count(app.Get(),L"ProtectedViewWindows",protectedCount)&&protectedCount==0;
 if(!word_evidence_allowed(e))return false;
 if(verifiedDoc)*verifiedDoc=doc;
 if(verifiedPos)*verifiedPos=start;
 return true;
}
struct WordProof {
 HWND focused=nullptr,root=nullptr;
 const void* context=nullptr;
 ULONGLONG observed=0;
 bool matches(HWND f,HWND r,const void* c)const noexcept {
   const ULONGLONG now=GetTickCount64();
   return focused&&root&&context&&now>=observed&&now-observed<=100&&focused==f&&root==r&&context==c;
 }
};
// Failure classes are fixed, non-content diagnostic metadata. An unknown
// or stale proof is never converted into permission to edit.
enum class WordProbeFailure { None, NativeObject, Identity, Policy, Stale };
inline WordProbeFailure word_evidence_failure(const WordEvidence& evidence) noexcept {
 if(!evidence.exact_window||!evidence.same_document)return WordProbeFailure::Identity;
 if(!word_evidence_allowed(evidence))return WordProbeFailure::Policy;
 return WordProbeFailure::None;
}
struct WordProbeResult {
 WordProof proof{};
 WordProbeFailure failure=WordProbeFailure::Stale;
};
// The caller has verified the exact Word process, thread, document view,
// consent, TSF readonly/disabled status and missing InputScope. Invoke the
// native model BEFORE the subsequent synchronous edit session, not under
// the TSF document lock. No proof is stored across callbacks.
inline WordProbeResult word_probe(HWND focus,HWND root,const void* context) noexcept {
 if(word_metadata_busy||!focus||!root||!context||GetFocus()!=focus||GetForegroundWindow()!=root)return {};
 const ULONGLONG started=GetTickCount64();
 WordProbeGuard guard;
 WordDispatch window;
 if(AccessibleObjectFromWindow(focus,OBJID_NATIVEOM,IID_IDispatch,
           reinterpret_cast<void**>(window.GetAddressOf()))!=S_OK||!window)
   return {{},WordProbeFailure::NativeObject};
 WordEvidence evidence;
 if(!word_document_metadata(window.Get(),root,evidence)){
   const auto failure=word_evidence_failure(evidence);
   return {{},failure==WordProbeFailure::None?WordProbeFailure::Policy:failure};
 }
 if(GetTickCount64()-started>100||GetFocus()!=focus||GetForegroundWindow()!=root||GetAncestor(focus,GA_ROOT)!=root)return {};
 return {{focus,root,context,GetTickCount64()},WordProbeFailure::None};
}
}
