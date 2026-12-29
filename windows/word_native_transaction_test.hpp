#pragma once
#include "word_scope_test.hpp"
#include "word_native_edit.hpp"
namespace cybtype::test {
// Drive the exact production transaction against a small isolated synthetic
// IDispatch document. No Word installation, files, real keyboard or network.
struct NativeTransactionFixture {
 WordFake win,doc,foreignDoc,selection,caret,range,app,permission,fields,forms,controls,views,font;
 const HWND hwnd=reinterpret_cast<HWND>(static_cast<ULONG_PTR>(0x1234));
 std::wstring text=L"test ghbdtn ";
 static constexpr long pos=12;
 bool fresh=true;
 ULONGLONG ms=30;
 NativeTransactionFixture(){
   win.integer(L"Hwnd",0x1234);win.object(L"Document",&doc);win.object(L"Selection",&selection);
   win.object(L"Application",&app);doc.boolean(L"ReadOnly",false);doc.boolean(L"Final",false);
   doc.integer(L"ProtectionType",-1);doc.object(L"Permission",&permission);permission.boolean(L"Enabled",false);
   selection.object(L"Range",&caret);selection.integer(L"StoryType",1);selection.integer(L"Type",1);
   caret.object(L"Document",&doc);caret.integer(L"StoryType",1);caret.integer(L"Start",pos);caret.integer(L"End",pos);
   caret.object(L"Duplicate",&range);range.object(L"Document",&doc);range.integer(L"Start",pos);range.integer(L"End",pos);
   range.object(L"Font",&font);range.rangeText=&text;
   for(auto* n:{L"Bold",L"Italic",L"Underline",L"StrikeThrough",L"DoubleStrikeThrough",
                L"Hidden",L"Subscript",L"Superscript",L"SmallCaps",L"AllCaps",L"Color"}) font.integer(n,0);
   font.bstr(L"Name",L"Calibri");font.real(L"Size",11.0f);
   doc.object(L"Fields",&fields);doc.object(L"FormFields",&forms);doc.object(L"ContentControls",&controls);
   app.object(L"ProtectedViewWindows",&views);
   for(auto* c:{&fields,&forms,&controls,&views})c->integer(L"Count",0);
 }
 WordNativeResult run(long expectedPos=pos,IDispatch* expectedDoc=nullptr){
   return word_native_transaction(&win,hwnd,expectedDoc?expectedDoc:&doc,expectedPos,L"ghbdtn ",L"привет ",
       [&](){return fresh;},[&](){return ms;});
 }
 bool clean(){
   for(auto* f:{&win,&doc,&foreignDoc,&selection,&caret,&range,&app,&permission,&fields,&forms,&controls,&views,&font})
     if(f->unexpected||f->refs!=1)return false;
   return true;
 }
 bool refused(WordNativeResult result,WordNativeResult expected) {
   return result==expected&&range.puts==0&&text==L"test ghbdtn "&&clean();
 }
};
inline bool test_word_native_transaction(){
 using R=WordNativeResult;
 {NativeTransactionFixture f;if(f.run()!=R::Success||f.range.puts!=1||f.range.setRanges!=3||
    f.text!=L"test привет "||f.caret.property(L"Start").number!=NativeTransactionFixture::pos||
    f.caret.property(L"End").number!=NativeTransactionFixture::pos||!f.clean())return false;}
 {NativeTransactionFixture f;f.text=L"test превет ";
    const auto run=[&](){return word_native_transaction(&f.win,f.hwnd,&f.doc,12,L"превет ",L"привет ",
       [&](){return f.fresh;},[&](){return f.ms;},false);};
    if(run()!=R::Success||f.text!=L"test привет "||f.range.puts!=1||
       f.caret.property(L"Start").number!=12||!f.clean())return false;}
 {NativeTransactionFixture f;f.text=L"test превет ";f.font.property(L"Bold").number=9999999;
    if(word_native_transaction(&f.win,f.hwnd,&f.doc,12,L"превет ",L"привет ",
      [&](){return f.fresh;},[&](){return f.ms;},false)!=R::Font||
      f.text!=L"test превет "||f.range.puts||!f.clean())return false;}
 {NativeTransactionFixture f;f.doc.property(L"ReadOnly").number=-1;if(!f.refused(f.run(),R::Metadata))return false;}
 {NativeTransactionFixture f;if(!f.refused(f.run(12,&f.foreignDoc),R::Identity))return false;}
 {NativeTransactionFixture f;if(f.run(11)!=R::SuccessBoundary||f.range.puts!=1||
    f.text!=L"test привет "||f.caret.property(L"Start").number!=NativeTransactionFixture::pos||!f.clean())return false;}
 {NativeTransactionFixture f;f.text=L"ghbdtn ";f.caret.property(L"Start").number=7;f.caret.property(L"End").number=7;
    if(f.run(6)!=R::SuccessBoundary||f.text!=L"привет "||f.range.puts!=1||f.range.setRanges!=2||!f.clean())return false;}
 {NativeTransactionFixture f;if(!f.refused(f.run(10),R::Caret))return false;}
 {NativeTransactionFixture f;if(!f.refused(f.run(13),R::Caret))return false;}
 {NativeTransactionFixture f;f.text=L"testxghbdtn ";if(f.run(11)!=R::TextMismatch||f.range.puts||f.text!=L"testxghbdtn "||!f.clean())return false;}
 {NativeTransactionFixture f;f.text=L"test ghbdtx ";if(f.run(11)!=R::TextMismatch||f.range.puts||f.text!=L"test ghbdtx "||!f.clean())return false;}
 {NativeTransactionFixture f;f.fresh=false;if(!f.refused(f.run(11),R::Stale))return false;}
 {NativeTransactionFixture f;f.range.onSetRange=[&](){f.fresh=false;};if(!f.refused(f.run(11),R::Stale))return false;}
 {NativeTransactionFixture f;f.range.onSetRange=[&](){f.caret.property(L"Start").number=11;f.caret.property(L"End").number=11;};
    if(!f.refused(f.run(11),R::FinalCaret))return false;}
 {NativeTransactionFixture f;f.range.failSetRange=true;if(!f.refused(f.run(),R::Range))return false;}
 {NativeTransactionFixture f;f.text=L"test ghbdtx ";if(f.run()!=R::TextMismatch||f.range.puts||f.text!=L"test ghbdtx "||!f.clean())return false;}
 {NativeTransactionFixture f;f.range.onSetRange=[&](){f.doc.property(L"ReadOnly").number=-1;};
   if(!f.refused(f.run(),R::FinalMetadata))return false;}
 {NativeTransactionFixture f;f.range.onSetRange=[&](){f.caret.property(L"Start").number=11;f.caret.property(L"End").number=11;};
   if(!f.refused(f.run(),R::FinalCaret))return false;}
 {NativeTransactionFixture f;f.font.property(L"Bold").number=9999999;if(!f.refused(f.run(),R::Font))return false;}
 {NativeTransactionFixture f;f.font.property(L"Name").type=VT_EMPTY;if(!f.refused(f.run(),R::Font))return false;}
 {NativeTransactionFixture f;f.ms=101;if(!f.refused(f.run(),R::Timeout))return false;}
 {NativeTransactionFixture f;f.fresh=false;if(!f.refused(f.run(),R::Stale))return false;}
 {NativeTransactionFixture f;f.range.failPut=true;if(!f.refused(f.run(),R::Put))return false;}
 return true;
}
}
