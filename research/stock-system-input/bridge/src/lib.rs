//! Only the synthetic research fixture links this crate.
#[path="../../gate.rs"]
mod gate;
#[path="../../token.rs"]
mod token;
use cybtype_core::{correct_word_boundary,Mode,Personal};

// Only the curated predeclared synthetic tokens may enter this laboratory bridge.
// No other data is processed; the caller checks the exact fixture and range.
#[no_mangle]
pub unsafe extern "C" fn lab_correct_fixture(input:*const u16,n:u32,out:*mut u16,cap:u32)->u32 {
    if input.is_null()||out.is_null()||n==0||n>20||cap<n{return 0}
    let units=unsafe{std::slice::from_raw_parts(input,n as usize)};
    let Ok(text)=String::from_utf16(units) else{return 0};
    if !matches!(text.as_str(),"ghbdtn "|"руддщ "|"recieve "|"превет "|"зеленый "){return 0}
    let result=correct_word_boundary(&text,Mode::Lite,&Personal::default());
    let corrected:Vec<u16>=result.text.encode_utf16().collect();
    if corrected.len()!=n as usize||result.text==text{return 0}
    unsafe{std::ptr::copy_nonoverlapping(corrected.as_ptr(),out,corrected.len())};
    n
}
