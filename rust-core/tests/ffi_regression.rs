// Deterministic contract stress: all raw pointers refer to allocated, aligned,
// disjoint buffers. Never invoke the ABI with an invalid readable extent.
use cybtype_core::{correct_boundary,correct_initial_boundary,correct_word_boundary,correct_noninitial_boundary,
    cybtype_correct_personal_utf16,cybtype_correct_initial_utf16,cybtype_correct_word_utf16,cybtype_correct_noninitial_utf16,
    Mode,Personal,Correction,FLAG_CHANGED,FLAG_LAYOUT,MAX_OWNED_UTF16};

type Abi=unsafe extern "C" fn(*const u16,u32,*mut u16,u32,u32,*mut u32,*const Personal)->i32;
type Safe=fn(&str,Mode,&Personal)->Correction;
fn next(seed:&mut u32)->u32 {
    *seed^=*seed<<13;*seed^=*seed>>17;*seed^=*seed<<5;*seed
}
#[test]
fn allocated_buffer_contract_matches_safe_core_under_malformed_utf16_and_capacity_stress() {
    let mut p=Personal::default();
    assert!(p.add_word("customword"));
    assert!(p.add_exception("ghbdtn"));
    assert!(p.add_shortcut("дбр","Добрый день"));
    let routes:[(Abi,Safe);4]=[(cybtype_correct_personal_utf16,correct_boundary),
        (cybtype_correct_initial_utf16,correct_initial_boundary),(cybtype_correct_word_utf16,correct_word_boundary),
        (cybtype_correct_noninitial_utf16,correct_noninitial_boundary)];
    let symbols=[0x0061,0x0062,0x0041,0x0039,0x0020,0x002e,0x0040,0x002f,0x005f,
        0x0430,0x044f,0x0451,0x0401,0x041f,0x0420,0x0301,0x202e,0x0000,0x007f,
        0xd800,0xdc00,0xd83d,0xde00,0xffff,0x4e00,0x00a0];
    let mut seed=0x791b_2df3u32;
    let mut exercised=0;
    for i in 0..6000 {
        let mut input:Vec<u16>=if i%3==0 {
            let samples=["ghbdtn ","дбр ","превет ","accdess ","git ghbdtn ","здра вствуйте ",
                "🙂 ","email@example.invalid ","", "a ","компьютер ","customword ","привет коллеги ","спросил ult "];
            samples[(next(&mut seed) as usize)%samples.len()].encode_utf16().collect()
        }else{
            let len=next(&mut seed) as usize%88;
            (0..len).map(|_|symbols[next(&mut seed) as usize%symbols.len()]).collect()
        };
        if i%7==0{input.push(0x20);}
        // Allocate at least one aligned unit even when the length is zero.
        let len=input.len();
        if input.is_empty(){input.push(0);}
        let raw_mode=next(&mut seed)%5;
        let capacity=next(&mut seed) as usize%88;
        let text=String::from_utf16(&input[..len]).ok();
        let mode=match raw_mode{0=>Some(Mode::Off),1=>Some(Mode::Lite),2=>Some(Mode::Smart),_=>None};
        for (ffi,safe) in routes {
            let mut out=[0xa55au16;96];
            let mut flags=0x5aa5_ffffu32;
            let expected=if len<=MAX_OWNED_UTF16 && capacity<=MAX_OWNED_UTF16 {
                text.as_ref().zip(mode).map(|(s,m)|safe(s,m,&p))
                .filter(|r|r.text.encode_utf16().count()<=capacity)
            } else {None};
            // SAFETY: disjoint allocated buffers, lengths <= actual allocation.
            let n=unsafe{ffi(input.as_ptr(),len as u32,out.as_mut_ptr(),capacity as u32,raw_mode,&mut flags,&p)};
            if let Some(result)=expected {
                let units:Vec<_>=result.text.encode_utf16().collect();
                assert_eq!(n,units.len() as i32);
                assert_eq!(&out[..units.len()],&units);
                assert!(out[units.len()..].iter().all(|v|*v==0xa55a));
                let bits=(if result.layout_changed{FLAG_LAYOUT}else{0}) |
                    (if Some(&result.text)!=text.as_ref(){FLAG_CHANGED}else{0});
                assert_eq!(flags,bits);
            }else{
                assert_eq!(n,-1);
                assert_eq!(out,[0xa55a;96]);
                assert_eq!(flags,0x5aa5_ffff);
            }
            exercised+=1;
        }
    }
    assert_eq!(exercised,24_000);
}
