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
 WordNativeObjectUnavailable, WordIdentityDenied, WordPolicyDenied, WordProofStale, EditLockDenied, WordIdleProbeStarted, WordIdleProbeAllowed, WordIdleProbeDenied, WordEditSinkReady, WordEditSinkDenied, WordEditObserved, WordAsyncReadRequested, WordAsyncReadEntered, WordAsyncReadDenied, WordAsyncCandidate, WordNativeEditDenied, WordRangeRejected, WordBoundaryReady, WordSelectionInvalidated, WordCaretSnapshotDenied,
 WordNativePrecondition, WordNativeObject, WordNativeMetadata, WordNativeIdentity, WordNativeCaret, WordNativeRange, WordNativeText, WordNativeFinalMetadata, WordNativeFinalCaret, WordNativeFont, WordNativeTimeout, WordNativeStale, WordNativePut, WordNativeGeneration, WordNativeEventLost, WordNativeContextLost, WordNativeBoundaryResolved,
 WordReadStale, WordReadCaret, WordReadScope, WordReadClone, WordReadExtent, WordReadText, WordReadBoundary, WordReadShape, WordReadDictionary, WordReadNoChange, WordReadQueue, Count
};
inline constexpr DWORD WordStageCount=static_cast<DWORD>(WordStage::Count);
static_assert(WordStageCount>64&&WordStageCount<96);
inline constexpr DWORD WordDiagMagic=0x43595744;
inline constexpr wchar_t WordDiagMap[]=L"Local\\CybSpark.CybType.WordDiagnostic.v8";
struct WordDiagData { DWORD magic; volatile LONG active, flagsLow, flagsHigh, flagsExtra, last; };
static_assert(sizeof(WordDiagData)==24);
struct WordDiagSnapshot { ULONGLONG flags=0; DWORD extra=0,last=0; };
inline constexpr ULONGLONG stage_bit(WordStage stage){
 const auto n=static_cast<DWORD>(stage);return n<64&&n<WordStageCount?(ULONGLONG{1}<<n):0;
}
inline constexpr DWORD word_stage_extra_mask=(DWORD{1}<<(WordStageCount-64))-1;
inline bool word_stage_present(WordDiagSnapshot data,WordStage stage) noexcept {
 const auto n=static_cast<DWORD>(stage);
 if(n>=WordStageCount)return false;
 return n<64?(data.flags&stage_bit(stage))!=0:(data.extra&(DWORD{1}<<(n-64)))!=0;
}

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
   const DWORD low=static_cast<DWORD>(InterlockedCompareExchange(&data_->flagsLow,0,0));
   const DWORD high=static_cast<DWORD>(InterlockedCompareExchange(&data_->flagsHigh,0,0));
   out.flags=(static_cast<ULONGLONG>(high)<<32)|low;
   out.extra=static_cast<DWORD>(InterlockedCompareExchange(&data_->flagsExtra,0,0))&word_stage_extra_mask;
   const DWORD last=static_cast<DWORD>(InterlockedCompareExchange(&data_->last,0,0));
   out.last=last<=WordStageCount?last:0;return true;
 }
 void reset(){
   if(data_&&data_->magic==WordDiagMagic){InterlockedExchange(&data_->flagsLow,0);InterlockedExchange(&data_->flagsHigh,0);InterlockedExchange(&data_->flagsExtra,0);InterlockedExchange(&data_->last,0);}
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
 const auto n=static_cast<DWORD>(stage);if(n>=WordStageCount)return;
 HANDLE h=OpenFileMappingW(FILE_MAP_WRITE,FALSE,WordDiagMap);if(!h)return;
 try { if(word_preview()){
   auto* d=static_cast<WordDiagData*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(WordDiagData)));
   if(d){
     if(d->magic==WordDiagMagic&&InterlockedCompareExchange(&d->active,0,0)==1){
       if(n<32)InterlockedOr(&d->flagsLow,static_cast<LONG>(DWORD{1}<<n));
       else if(n<64)InterlockedOr(&d->flagsHigh,static_cast<LONG>(DWORD{1}<<(n-32)));
       else InterlockedOr(&d->flagsExtra,static_cast<LONG>(DWORD{1}<<(n-64)));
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
 case WordStage::WordIdleProbeStarted:return L"Пробная проверка Word вне обработки клавиши";
 case WordStage::WordIdleProbeAllowed:return L"Модель документа доступна вне обработки клавиши";
 case WordStage::WordIdleProbeDenied:return L"Модель документа недоступна или неизвестна вне обработки клавиши";
 case WordStage::WordEditSinkReady:return L"Подписка на события выделения Word подключена";
 case WordStage::WordEditSinkDenied:return L"Word не предоставил события выделения";
 case WordStage::WordEditObserved:return L"Подтверждена позиция курсора после ввода";
 case WordStage::WordAsyncReadRequested:return L"Запрошена отложенная сессия чтения TSF";
 case WordStage::WordAsyncReadEntered:return L"Отложенная сессия чтения TSF предоставлена";
 case WordStage::WordAsyncReadDenied:return L"Отложенная сессия чтения TSF отклонена";
 case WordStage::WordAsyncCandidate:return L"Подтверждён свежий словарный токен для исправления";
 case WordStage::WordNativeEditDenied:return L"Word не подтвердил точную безопасную замену";
 case WordStage::WordRangeRejected:return L"Последовательность позиций курсора не подтверждена";
 case WordStage::WordBoundaryReady:return L"Подтверждена граница последовательности свежего ввода";
 case WordStage::WordSelectionInvalidated:return L"Событие Word отменило ожидающее исправление";
 case WordStage::WordCaretSnapshotDenied:return L"NativeOM не подтвердил обычную позицию курсора";
 case WordStage::WordNativePrecondition:return L"Не выполнены начальные условия безопасной записи";
 case WordStage::WordNativeObject:return L"NativeOM недоступен перед точной заменой";
 case WordStage::WordNativeMetadata:return L"Метаданные Word изменились перед заменой";
 case WordStage::WordNativeIdentity:return L"Идентичность документа не совпала";
 case WordStage::WordNativeCaret:return L"Позиция курсора не совпала с границей";
 case WordStage::WordNativeRange:return L"Word не подтвердил точные границы диапазона";
 case WordStage::WordNativeText:return L"Текст NativeOM не совпал с кандидатом TSF";
 case WordStage::WordNativeFinalMetadata:return L"Повторная проверка ограничений документа отклонена";
 case WordStage::WordNativeFinalCaret:return L"Повторная проверка позиции курсора отклонена";
 case WordStage::WordNativeFont:return L"Однородное оформление не подтверждено";
 case WordStage::WordNativeTimeout:return L"Истёк лимит 100 мс безопасной записи";
 case WordStage::WordNativeStale:return L"Состояние изменилось перед записью";
 case WordStage::WordNativePut:return L"Word отказал в изменении точного диапазона";
 case WordStage::WordNativeGeneration:return L"Кандидат устарел или был отменён";
 case WordStage::WordNativeEventLost:return L"Подписка на события Word потеряна";
 case WordStage::WordNativeContextLost:return L"Контекст TSF или фокус Word изменился";
 case WordStage::WordNativeBoundaryResolved:return L"Подтверждён отложенный сдвиг на один пробел";
 case WordStage::WordReadStale:return L"Отложенное чтение устарело или контекст изменился";
 case WordStage::WordReadCaret:return L"TSF не подтвердил пустое выделение";
 case WordStage::WordReadScope:return L"TSF не подтвердил допустимую область чтения";
 case WordStage::WordReadClone:return L"Не удалось клонировать диапазон курсора";
 case WordStage::WordReadExtent:return L"TSF не подтвердил длину свежего диапазона";
 case WordStage::WordReadText:return L"Свежий диапазон TSF не содержит подтверждённое слово и пробел";
 case WordStage::WordReadBoundary:return L"Не подтверждена предыдущая граница TSF";
 case WordStage::WordReadShape:return L"Свежий токен не простой буквенный";
 case WordStage::WordReadDictionary:return L"Личный словарь не прошёл проверку";
 case WordStage::WordReadNoChange:return L"Нет однозначной замены раскладки";
 case WordStage::WordReadQueue:return L"Не удалось отложить безопасную запись";
 default:return L"Нет наблюдения";
 }
}
}
