#pragma once
#include <windows.h>
#include "settings.hpp"

namespace cybtype {
// Opt-in, session-only stage flags. No count, typed characters, VK/scan code,
// text, timestamps, window names, paths, or persistent file is recorded.
enum class WordStage : DWORD {
 Activation, ActivationDenied, SinkReady, SinkDenied, TestCallback,
 EditCallback, PermissionDenied, ProcessDenied, SurfaceDenied, Protected,
 Disabled, ReadOnly, ScopeMissing, ScopeOther, ScopeAllowed,
 EditDenied, CaretDenied, OwnedRangeDenied, ConfigDenied, CompositionDenied, ChangeDenied, CompositionStarted,
 Correction, Boundary, WordMetadataAllowed, WordMetadataDenied,
 WordNativeObjectUnavailable, WordIdentityDenied, WordPolicyDenied, WordProofStale, EditLockDenied, Count
};
inline constexpr DWORD WordStageCount=static_cast<DWORD>(WordStage::Count);
static_assert(WordStageCount<32);
inline constexpr DWORD WordDiagMagic=0x43595744;
inline constexpr wchar_t WordDiagMap[]=L"Local\\CybSpark.CybType.WordDiagnostic.v2";
struct WordDiagData { DWORD magic; volatile LONG active, flags, last; };
static_assert(sizeof(WordDiagData)==16);
struct WordDiagSnapshot { DWORD flags=0; DWORD last=0; };
inline constexpr DWORD stage_bit(WordStage stage){
 const auto n=static_cast<DWORD>(stage);return n<WordStageCount?(DWORD{1}<<n):0;
}
inline constexpr DWORD word_stage_mask=(DWORD{1}<<WordStageCount)-1;

class WordDiagSession {
 HANDLE map_=nullptr;WordDiagData* data_=nullptr;
 public:
 WordDiagSession()=default;
 WordDiagSession(const WordDiagSession&)=delete;
 WordDiagSession& operator=(const WordDiagSession&)=delete;
 ~WordDiagSession(){close();}
 bool open(){
   if(map_)return false;
   auto sd=private_permission_acl();if(!sd)return false;
   SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
   SetLastError(ERROR_SUCCESS);
   map_=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(WordDiagData),WordDiagMap);
   const bool fresh=map_&&GetLastError()!=ERROR_ALREADY_EXISTS;LocalFree(sd);
   if(!fresh){if(map_)CloseHandle(map_);map_=nullptr;return false;}
   data_=static_cast<WordDiagData*>(MapViewOfFile(map_,FILE_MAP_ALL_ACCESS,0,0,sizeof(WordDiagData)));
   if(!data_){close();return false;}
   ZeroMemory(data_,sizeof(*data_));data_->magic=WordDiagMagic;
   InterlockedExchange(&data_->active,1);return true;
 }
 bool snapshot(WordDiagSnapshot& out){
   out={};if(!data_||data_->magic!=WordDiagMagic||InterlockedCompareExchange(&data_->active,0,0)!=1)return false;
   out.flags=static_cast<DWORD>(InterlockedCompareExchange(&data_->flags,0,0))&word_stage_mask;
   const DWORD last=static_cast<DWORD>(InterlockedCompareExchange(&data_->last,0,0));
   out.last=last<=WordStageCount?last:0;return true;
 }
 void reset(){
   if(data_&&data_->magic==WordDiagMagic){InterlockedExchange(&data_->flags,0);InterlockedExchange(&data_->last,0);}
 }
 void close(){
   if(data_){InterlockedExchange(&data_->active,0);reset();UnmapViewOfFile(data_);data_=nullptr;}
   if(map_)CloseHandle(map_);map_=nullptr;
 }
};
// Open only the panel-created mapping. The caller restricts this to the Word
// process, and the verified live Word preview consent must still be active.
// No permission to modify a document can ever derive from these flags.
inline void record_word_stage(WordStage stage) noexcept {
 const DWORD bit=stage_bit(stage);if(!bit)return;
 HANDLE h=OpenFileMappingW(FILE_MAP_WRITE,FALSE,WordDiagMap);if(!h)return;
 try { if(word_preview()){
   auto* d=static_cast<WordDiagData*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(WordDiagData)));
   if(d){
     if(d->magic==WordDiagMagic&&InterlockedCompareExchange(&d->active,0,0)==1){
       InterlockedOr(&d->flags,static_cast<LONG>(bit));
       InterlockedExchange(&d->last,static_cast<LONG>(static_cast<DWORD>(stage)+1));
     }
     UnmapViewOfFile(d);
   }
 }}catch(...){/* Diagnostic metadata is best-effort only. */}
 CloseHandle(h);
}
inline const wchar_t* word_stage_label(WordStage stage){
 switch(stage){
 case WordStage::Activation:return L"Служба ввода активирована";
 case WordStage::ActivationDenied:return L"Активация отклонена (среда или режим)";
 case WordStage::SinkReady:return L"Приём событий TSF подключён";
 case WordStage::SinkDenied:return L"Подключение событий TSF не удалось";
 case WordStage::TestCallback:return L"Word передал запрос на обработку ввода";
 case WordStage::EditCallback:return L"Word передал событие редактирования";
 case WordStage::PermissionDenied:return L"Помощник не разрешён";
 case WordStage::ProcessDenied:return L"Приложение или исключение запрещает ввод";
 case WordStage::SurfaceDenied:return L"Фокус или поверхность документа не подтверждены";
 case WordStage::Protected:return L"Защищённое окно";
 case WordStage::Disabled:return L"Контекст ввода отключён";
 case WordStage::ReadOnly:return L"Документ только для чтения или статус неизвестен";
 case WordStage::ScopeMissing:return L"Word не сообщил тип текстового поля (InputScope)";
 case WordStage::ScopeOther:return L"Тип поля не подтверждён как обычный текст";
 case WordStage::ScopeAllowed:return L"Обычное текстовое поле подтверждено";
 case WordStage::EditDenied:return L"Вызванная сессия редактирования вернула отказ";
 case WordStage::CaretDenied:return L"Курсор/выделение не подтверждены";
 case WordStage::OwnedRangeDenied:return L"Собственный диапазон изменился или курсор перемещён";
 case WordStage::ConfigDenied:return L"Личный словарь не прошёл проверку";
 case WordStage::CompositionDenied:return L"Word отказал в начале композиции";
 case WordStage::ChangeDenied:return L"Изменение композиции отклонено";
 case WordStage::CompositionStarted:return L"Композиция начата";
 case WordStage::Correction:return L"Исправление собственной композиции выполнено";
 case WordStage::Boundary:return L"Граница слова обработана";
 case WordStage::WordMetadataAllowed:return L"Word подтвердил обычную редактируемую область документа";
 case WordStage::WordMetadataDenied:return L"Модель документа Word не подтвердила безопасную область";
 case WordStage::WordNativeObjectUnavailable:return L"Word не передал интерфейс NativeOM";
 case WordStage::WordIdentityDenied:return L"Не подтверждена идентичность окна, выделения и документа";
 case WordStage::WordPolicyDenied:return L"Метаданные документа не подтвердили обычную редактируемую область";
 case WordStage::WordProofStale:return L"Истёк лимит проверки либо изменился фокус";
 case WordStage::EditLockDenied:return L"Синхронный вызов редактирования не был предоставлен";
 default:return L"Нет наблюдения";
 }
}
}
