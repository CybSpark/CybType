#pragma once
#include <cstdint>
struct WireFocus {
 std::uint64_t desktop;
 std::uint32_t process,thread;
 std::uint64_t root,element,layout;
};
static_assert(sizeof(WireFocus)==40,"Unexpected Win64 ABI");
extern "C" {
 void* lab_token_new();
 void lab_token_free(void*);
 void lab_token_start(void*);
 void lab_token_clear(void*);
 std::uint8_t lab_token_join(void*);
 std::uint8_t lab_token_push(void*,std::uint16_t);
 std::uint8_t lab_token_backspace(void*);
 std::uint32_t lab_token_finish(void*,std::uint16_t*,std::uint32_t);
 void* lab_gate_new();
 void lab_gate_free(void*);
 void lab_gate_enable(void*,std::uint8_t);
 void lab_gate_invalidate(void*);
 std::uint64_t lab_gate_begin(void*,WireFocus,std::uint64_t);
 std::uint64_t lab_gate_refresh(void*,WireFocus,std::uint64_t);
 std::uint8_t lab_gate_ready(void*,WireFocus,std::uint64_t);
 std::uint8_t lab_gate_publish(void*,std::uint64_t,std::uint16_t,std::uint64_t);
 std::uint8_t lab_gate_plan(void*,WireFocus,std::uint32_t,std::uint32_t,std::uint64_t);
 std::uint8_t lab_gate_commit(void*,WireFocus,std::uint32_t,std::uint32_t,std::uint64_t,std::uint8_t);
 std::uint32_t lab_correct_fixture(const std::uint16_t*,std::uint32_t,std::uint16_t*,std::uint32_t,std::uint8_t,std::uint16_t*);
}
// Four explicit positive facts and three explicit negative facts. Unknown
// is encoded as zero. Only the exact owned metadata fixture can supply all.
constexpr std::uint16_t proven_facts=1|(1<<2)|(1<<4)|(1<<6)|(2<<8)|(2<<10)|(2<<12);
