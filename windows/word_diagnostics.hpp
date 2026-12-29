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
 WordNativePrecondition, WordNativeObject, WordNativeMetadata, WordNativeIdentity, WordNativeCaret, WordNativeRange, WordNativeText, WordNativeFinalMetadata, WordNativeFinalCaret, WordNativeFont, WordNativeTimeout, WordNativeStale, WordNativePut, WordNativeGeneration, WordNativeEventLost, WordNativeContextLost, WordNativeBoundaryResolved, WordSampleSuperseded,
 WordColdBaselineQueued, WordColdBaselineCancelledByKey, WordColdBaselineCancelledByEvent, WordColdBaselineCancelledOther, WordColdBaselineRejected, WordColdSeedReady, WordColdSeedExpired, WordColdNoBaseline, WordColdSeedFirstAccepted, WordColdSeedFirstRejected, WordColdRetryQueued, WordColdRetryStarted, WordColdRetryAccepted, WordColdRetryRejected, WordColdRetrySuperseded, WordColdSeedInvalidated, WordColdRetryPostFailed, WordColdBaselinePostFailed, WordColdPreKeyStarted, WordColdPreKeyAccepted, WordColdPreKeyRejected, WordChainLetterRejected, WordChainRetryQueued, WordChainRetryAccepted, WordChainRetryRejected, WordAsyncStale, WordAsyncScopeDenied, WordAsyncSpanDenied, WordAsyncPriorDenied, WordAsyncRuleDenied, WordParagraphRefresh, WordAsyncPriorApi, Count
};
inline constexpr DWORD WordStageCount=static_cast<DWORD>(WordStage::Count);
static_assert(WordStageCount>64&&WordStageCount<=96);
inline constexpr DWORD WordDiagMagic=0x43595744;
inline constexpr wchar_t WordDiagMap[]=L"Local\\CybSpark.CybType.WordDiagnostic.v12";
enum class DiagnosticTarget : unsigned { Word, ChatGPT };
inline constexpr DWORD ChatDiagMagic=0x43594348;
inline constexpr wchar_t ChatDiagMap[]=L"Local\\CybSpark.CybType.ChatDiagnostic.v1";
inline DWORD diagnostic_magic(DiagnosticTarget t) noexcept {return t==DiagnosticTarget::Word?WordDiagMagic:ChatDiagMagic;}
inline const wchar_t* diagnostic_map(DiagnosticTarget t) noexcept {return t==DiagnosticTarget::Word?WordDiagMap:ChatDiagMap;}
inline bool diagnostic_session_enabled(DiagnosticTarget t){
 return t==DiagnosticTarget::Word?word_preview():universal_mode()&&enabled();
}
// ChatGPT may report only common stage flags; it cannot report any of the
// Word document/policy events, even through the shared internal record type.
inline bool diagnostic_stage_allowed(DiagnosticTarget t,WordStage stage) noexcept {
 const auto n=static_cast<DWORD>(stage);
 return n<WordStageCount&&(t==DiagnosticTarget::Word||n<=static_cast<DWORD>(WordStage::Boundary)||stage==WordStage::EditLockDenied);
}
struct WordDiagData { DWORD magic; volatile LONG active, flagsLow, flagsHigh, flagsExtra, last; };
static_assert(sizeof(WordDiagData)==24);
inline constexpr ULONGLONG stage_bit(WordStage stage){
 const auto n=static_cast<DWORD>(stage);return n<64&&n<WordStageCount?(ULONGLONG{1}<<n):0;
}
inline constexpr DWORD stage_extra_bit(WordStage stage){
 const auto n=static_cast<DWORD>(stage);return n>=64&&n<WordStageCount?(DWORD{1}<<(n-64)):0;
}
inline constexpr DWORD word_stage_extra_mask=(~DWORD{0})>>(96-WordStageCount);
struct WordDiagSnapshot {
 ULONGLONG flags=0; DWORD extra=0,last=0;
 bool has(WordStage stage)const noexcept{return (flags&stage_bit(stage))||(extra&stage_extra_bit(stage));}
 bool empty()const noexcept{return !flags&&!extra&&!last;}
};
static_assert(stage_bit(WordStage::WordSampleSuperseded)==(ULONGLONG{1}<<63));
static_assert(stage_extra_bit(WordStage::WordColdBaselineQueued)==1);
static_assert(stage_extra_bit(WordStage::Count)==0);

class WordDiagSession {
 HANDLE map_=nullptr;WordDiagData* data_=nullptr;DiagnosticTarget target_=DiagnosticTarget::Word;
 public:
 WordDiagSession()=default;
 WordDiagSession(const WordDiagSession&)=delete;
 WordDiagSession& operator=(const WordDiagSession&)=delete;
 ~WordDiagSession(){close();}
 bool open(DiagnosticTarget target=DiagnosticTarget::Word){
   if(map_)return false;
   target_=target;
   auto sd=private_permission_acl();if(!sd)return false;
   SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
   SetLastError(ERROR_SUCCESS);
   map_=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(WordDiagData),diagnostic_map(target_));
   const bool fresh=map_&&GetLastError()!=ERROR_ALREADY_EXISTS;LocalFree(sd);
   if(!fresh){if(map_)CloseHandle(map_);map_=nullptr;return false;}
   data_=static_cast<WordDiagData*>(MapViewOfFile(map_,FILE_MAP_ALL_ACCESS,0,0,sizeof(WordDiagData)));
   if(!data_){close();return false;}
   ZeroMemory(data_,sizeof(*data_));data_->magic=diagnostic_magic(target_);
   InterlockedExchange(&data_->active,1);return true;
 }
 bool snapshot(WordDiagSnapshot& out){
   out={};if(!data_||data_->magic!=diagnostic_magic(target_)||InterlockedCompareExchange(&data_->active,0,0)!=1)return false;
   const DWORD low=static_cast<DWORD>(InterlockedCompareExchange(&data_->flagsLow,0,0));
   const DWORD high=static_cast<DWORD>(InterlockedCompareExchange(&data_->flagsHigh,0,0));
   out.flags=(static_cast<ULONGLONG>(high)<<32)|low;
   out.extra=static_cast<DWORD>(InterlockedCompareExchange(&data_->flagsExtra,0,0))&word_stage_extra_mask;
   const DWORD last=static_cast<DWORD>(InterlockedCompareExchange(&data_->last,0,0));
   out.last=last&&diagnostic_stage_allowed(target_,static_cast<WordStage>(last-1))?last:0;
   if(target_==DiagnosticTarget::ChatGPT){
     const ULONGLONG common=(ULONGLONG{1}<<(static_cast<DWORD>(WordStage::Boundary)+1))-1;
     out.flags&=common|stage_bit(WordStage::EditLockDenied);out.extra=0;
   }
   return true;
 }
 void reset(){
   if(data_&&data_->magic==diagnostic_magic(target_)){InterlockedExchange(&data_->flagsLow,0);InterlockedExchange(&data_->flagsHigh,0);InterlockedExchange(&data_->flagsExtra,0);InterlockedExchange(&data_->last,0);}
 }
 void close(){
   if(data_){InterlockedExchange(&data_->active,0);reset();UnmapViewOfFile(data_);data_=nullptr;}
   if(map_)CloseHandle(map_);map_=nullptr;
 }
};
// Open only the target-specific panel-created mapping. The TSF caller
// restricts the process identity and the matching live consent is required.
// No permission to modify a document can ever derive from these flags.
inline void record_diagnostic_stage(DiagnosticTarget target,WordStage stage) noexcept {
 if(!diagnostic_stage_allowed(target,stage))return;
 const ULONGLONG bit=stage_bit(stage);const DWORD extra=stage_extra_bit(stage);if(!bit&&!extra)return;
 HANDLE h=OpenFileMappingW(FILE_MAP_WRITE,FALSE,diagnostic_map(target));if(!h)return;
 try { if(diagnostic_session_enabled(target)){
   auto* d=static_cast<WordDiagData*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(WordDiagData)));
   if(d){
     if(d->magic==diagnostic_magic(target)&&InterlockedCompareExchange(&d->active,0,0)==1){
       if(extra)InterlockedOr(&d->flagsExtra,static_cast<LONG>(extra));
       else if(bit&0xffffffffull)InterlockedOr(&d->flagsLow,static_cast<LONG>(bit));
       else InterlockedOr(&d->flagsHigh,static_cast<LONG>(bit>>32));
       InterlockedExchange(&d->last,static_cast<LONG>(static_cast<DWORD>(stage)+1));
     }
     UnmapViewOfFile(d);
   }
 }}catch(...){/* Diagnostic metadata is best-effort only. */}
 CloseHandle(h);
}
inline void record_word_stage(WordStage stage) noexcept {record_diagnostic_stage(DiagnosticTarget::Word,stage);}
inline void record_chat_stage(WordStage stage) noexcept {record_diagnostic_stage(DiagnosticTarget::ChatGPT,stage);}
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
 case WordStage::WordSampleSuperseded:return L"Следующая клавиша пришла до проверки позиции; слово пропущено";
 case WordStage::WordColdBaselineQueued:return L"Запрошена начальная проверка позиции";
 case WordStage::WordColdBaselineCancelledByKey:return L"Новая клавиша отменила ожидаемую начальную проверку";
 case WordStage::WordColdBaselineCancelledByEvent:return L"Событие Word отменило ожидаемую начальную проверку";
 case WordStage::WordColdBaselineCancelledOther:return L"Изменение контекста отменило начальную проверку";
 case WordStage::WordColdBaselineRejected:return L"Начальная проверка не подтвердила позицию";
 case WordStage::WordColdSeedReady:return L"Начальная позиция независимо подтверждена дважды";
 case WordStage::WordColdSeedExpired:return L"Начальная позиция устарела";
 case WordStage::WordColdNoBaseline:return L"Первый ввод пришёл без подтверждённой начальной позиции";
 case WordStage::WordColdSeedFirstAccepted:return L"Подтверждён первый сдвиг на один символ";
 case WordStage::WordColdSeedFirstRejected:return L"Первый сдвиг не совпал с начальной позицией";
 case WordStage::WordColdRetryQueued:return L"Нулевой сдвиг: запрошена повторная проверка";
 case WordStage::WordColdRetryStarted:return L"Повторная проверка началась";
 case WordStage::WordColdRetryAccepted:return L"Повторная проверка подтвердила ровно один сдвиг";
 case WordStage::WordColdRetryRejected:return L"Повторная проверка не подтвердила безопасный сдвиг";
 case WordStage::WordColdRetrySuperseded:return L"Новая клавиша отменила повторную проверку позиции";
 case WordStage::WordColdSeedInvalidated:return L"Событие Word аннулировало начальную позицию";
 case WordStage::WordColdRetryPostFailed:return L"Не удалось запланировать повторную проверку";
 case WordStage::WordColdBaselinePostFailed:return L"Не удалось запланировать начальную проверку";
 case WordStage::WordColdPreKeyStarted:return L"Начальная проверка до обработки первого ввода";
 case WordStage::WordColdPreKeyAccepted:return L"Начальная позиция подтверждена до обработки ввода";
 case WordStage::WordColdPreKeyRejected:return L"До обработки ввода позиция не подтверждена";
 case WordStage::WordChainLetterRejected:return L"Не подтверждён последовательный сдвиг внутри слова";
 case WordStage::WordChainRetryQueued:return L"Нулевой сдвиг внутри последовательности: запрошена повторная проверка";
 case WordStage::WordChainRetryAccepted:return L"Повторная проверка последовательности подтвердила ровно один сдвиг";
 case WordStage::WordChainRetryRejected:return L"Повторная проверка последовательности не подтвердила сдвиг";
 case WordStage::WordAsyncStale:return L"Асинхронное чтение отменено или устарело";
 case WordStage::WordAsyncScopeDenied:return L"Асинхронный допуск к тексту не подтверждён";
 case WordStage::WordAsyncSpanDenied:return L"Точный диапазон слова с пробелом не подтверждён";
 case WordStage::WordAsyncPriorDenied:return L"Граница перед словом не подтверждена";
 case WordStage::WordAsyncRuleDenied:return L"Словарное правило безопасной замены не подтверждено";
 case WordStage::WordParagraphRefresh:return L"После Enter начальная позиция обновляется непосредственно перед вводом";
 case WordStage::WordAsyncPriorApi:return L"Word не предоставил точный предыдущий символ для проверки границы";
 default:return L"Нет наблюдения";
 }
}
inline const wchar_t* diagnostic_stage_label(DiagnosticTarget target,WordStage stage) {
 if(target==DiagnosticTarget::ChatGPT){
   switch(stage){
   case WordStage::TestCallback:return L"ChatGPT передал запрос на обработку ввода";
   case WordStage::EditCallback:return L"ChatGPT передал событие редактирования";
   case WordStage::ScopeMissing:return L"ChatGPT не сообщил тип текстового поля (InputScope)";
   case WordStage::CompositionDenied:return L"ChatGPT не подтвердил начало композиции";
   default:break;
   }
 }
 return word_stage_label(stage);
}

}
