// Inert TSF COM service: no input or text sinks, no document access,
// no system-wide hooks, no communication, counters only in the probe process.
#include "aux_tsf_ids.hpp"
#include <atomic>
#include <new>
namespace {
std::atomic<long> objects{0},activations{0},deactivations{0};
class Service final:public ITfTextInputProcessor {
 std::atomic<ULONG> refs{1};bool active=false;
public:
 Service(){++objects;}
 ~Service(){--objects;}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
   if(!out)return E_POINTER;*out=nullptr;
   if(id==IID_IUnknown||id==IID_ITfTextInputProcessor){*out=static_cast<ITfTextInputProcessor*>(this);AddRef();return S_OK;}
   return E_NOINTERFACE;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{const ULONG n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr*,TfClientId)override{
   if(!lab_process()||active)return E_FAIL;
   active=true;++activations;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE Deactivate()override{
   if(!active)return E_FAIL;
   active=false;++deactivations;return S_OK;
 }
};
class Factory final:public IClassFactory {
 std::atomic<ULONG> refs{1};
public:
 Factory(){++objects;}
 ~Factory(){--objects;}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
   if(!out)return E_POINTER;*out=nullptr;
   if(id==IID_IUnknown||id==IID_IClassFactory){*out=static_cast<IClassFactory*>(this);AddRef();return S_OK;}
   return E_NOINTERFACE;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{const ULONG n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID id,void** out)override{
   if(!out)return E_POINTER;*out=nullptr;
   if(outer)return CLASS_E_NOAGGREGATION;
   if(!lab_process())return E_ACCESSDENIED;
   auto* p=new(std::nothrow) Service;
   if(!p)return E_OUTOFMEMORY;
   const HRESULT hr=p->QueryInterface(id,out);p->Release();return hr;
 }
 HRESULT STDMETHODCALLTYPE LockServer(BOOL lock)override{if(lock)++objects;else --objects;return S_OK;}
};
}
extern "C" __declspec(dllexport) HRESULT STDMETHODCALLTYPE DllGetClassObject(REFCLSID id,REFIID iid,void** out){
 if(!out)return E_POINTER;*out=nullptr;
 if(!lab_process()||id!=LabClsid)return CLASS_E_CLASSNOTAVAILABLE;
 auto* p=new(std::nothrow) Factory;
 if(!p)return E_OUTOFMEMORY;
 const HRESULT hr=p->QueryInterface(iid,out);p->Release();return hr;
}
extern "C" __declspec(dllexport) HRESULT STDMETHODCALLTYPE DllCanUnloadNow(){return objects.load()==0?S_OK:S_FALSE;}
extern "C" __declspec(dllexport) LONG WINAPI LabActivationCount(){return lab_process()?activations.load():-1;}
extern "C" __declspec(dllexport) LONG WINAPI LabDeactivationCount(){return lab_process()?deactivations.load():-1;}
