#pragma once
#include "word_scope.hpp"
#include <ocidl.h>
#include <atomic>
#include <new>
#include <functional>
#include <utility>
namespace cybtype {
// Word.ApplicationEvents4, verified on Word x86. Its selection/window/document
// events are cancellation hints only. Never inspect event argument content.
inline constexpr IID WordApplicationEvents4={0x00020a01,0,0,{0xc0,0,0,0,0,0,0,0x46}};
class WordCaretEventSink final:public IDispatch {
 std::atomic<ULONG> refs_{1};
 std::function<void()> cancel_;
 public:
 explicit WordCaretEventSink(std::function<void()> fn):cancel_(std::move(fn)){}
 void disarm()noexcept{cancel_={};}
 STDMETHODIMP QueryInterface(REFIID id,void** p)override{
  if(!p)return E_POINTER;*p=nullptr;
  if(id!=IID_IUnknown&&id!=IID_IDispatch&&id!=WordApplicationEvents4)return E_NOINTERFACE;
  *p=static_cast<IDispatch*>(this);AddRef();return S_OK;
 }
 STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}
 STDMETHODIMP_(ULONG) Release()override{auto n=--refs_;if(!n)delete this;return n;}
 STDMETHODIMP GetTypeInfoCount(UINT* n)override{if(!n)return E_POINTER;*n=0;return S_OK;}
 STDMETHODIMP GetTypeInfo(UINT,LCID,ITypeInfo**)override{return E_NOTIMPL;}
 STDMETHODIMP GetIDsOfNames(REFIID,LPOLESTR*,UINT,LCID,DISPID*)override{return DISP_E_UNKNOWNNAME;}
 STDMETHODIMP Invoke(DISPID,REFIID,LCID,WORD,DISPPARAMS*,VARIANT*,EXCEPINFO*,UINT*)override{
   // Cancel on any Word application event; do not read arguments or change
   // any by-reference values. SelectionChange is known to fire on movement
   // and not on ordinary letter/space input in the test Word version.
   try{if(cancel_)cancel_();}catch(...){}
   return S_OK;
 }
};
class WordCaretEvents {
 Microsoft::WRL::ComPtr<IConnectionPoint> point_;
 Microsoft::WRL::ComPtr<WordCaretEventSink> sink_;
 DWORD cookie_=0;
 public:
 WordCaretEvents()=default;
 WordCaretEvents(const WordCaretEvents&)=delete;
 WordCaretEvents& operator=(const WordCaretEvents&)=delete;
 ~WordCaretEvents(){close();}
 void close(){
   if(sink_)sink_->disarm();
   if(point_&&cookie_)point_->Unadvise(cookie_);
   cookie_=0;point_.Reset();sink_.Reset();
 }
 bool open(IDispatch* app,std::function<void()> cancel){
   if(cookie_)return false;
   Microsoft::WRL::ComPtr<IConnectionPointContainer> container;
   if(!app||app->QueryInterface(IID_PPV_ARGS(container.GetAddressOf()))!=S_OK||!container||
      container->FindConnectionPoint(WordApplicationEvents4,point_.GetAddressOf())!=S_OK||!point_){close();return false;}
   sink_.Attach(new(std::nothrow) WordCaretEventSink(std::move(cancel)));
   if(!sink_||point_->Advise(static_cast<IDispatch*>(sink_.Get()),&cookie_)!=S_OK||!cookie_){close();return false;}
   return true;
 }
 bool active()const noexcept{return cookie_!=0;}
};
struct WordCaretSnapshot {
 WordDispatch window,doc,app;
 long pos=-1;
};
inline bool word_caret_snapshot(HWND focus,HWND root,WordCaretSnapshot& out,bool full) noexcept{
 out={};
 if(word_metadata_busy||!focus||!root||GetFocus()!=focus||GetForegroundWindow()!=root)return false;
 const auto started=GetTickCount64();
 WordProbeGuard guard;
 if(AccessibleObjectFromWindow(focus,OBJID_NATIVEOM,IID_IDispatch,
           reinterpret_cast<void**>(out.window.GetAddressOf()))!=S_OK||!out.window)return false;
 WordEvidence evidence;WordDispatch verifiedDoc;long verifiedPos=-1;
 if(full&&!word_document_metadata(out.window.Get(),root,evidence,&verifiedDoc,&verifiedPos))return false;
 long hwnd=0,story=0,type=0,end=-2;
 WordDispatch selection,range,doc;
 if(!word_long(out.window.Get(),L"Hwnd",hwnd)||
    reinterpret_cast<HWND>(static_cast<ULONG_PTR>(static_cast<ULONG>(hwnd)))!=root||
    !word_object(out.window.Get(),L"Document",out.doc)||
    !word_object(out.window.Get(),L"Application",out.app)||
    !word_object(out.window.Get(),L"Selection",selection)||
    !word_long(selection.Get(),L"Type",type)||type!=1||
    !word_long(selection.Get(),L"StoryType",story)||story!=1||
    !word_object(selection.Get(),L"Range",range)||!word_object(range.Get(),L"Document",doc)||
    !word_same_identity(out.doc.Get(),doc.Get())||
    !word_long(range.Get(),L"StoryType",story)||story!=1||
    !word_long(range.Get(),L"Start",out.pos)||!word_long(range.Get(),L"End",end)||out.pos<0||out.pos!=end)return false;
 if(full&&(!word_same_identity(out.doc.Get(),verifiedDoc.Get())||verifiedPos!=out.pos))return false;
 return GetTickCount64()-started<=100&&GetFocus()==focus&&GetForegroundWindow()==root;
}
}
