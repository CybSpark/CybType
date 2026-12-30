//! Bounded model for the tagged, owned synthetic fixture only.
//! The Win32 lab authenticates the synthetic tag and native focus before
//! calling it. It is not a physical-input tracker or global input backend.
const CAPACITY:usize=80;

pub struct Token {
    units:[u16;CAPACITY],
    len:usize,
    valid:bool,
}
impl Default for Token {
    fn default()->Self {Self{units:[0;CAPACITY],len:0,valid:false}}
}
fn letter(u:u16)->bool {
    matches!(u,0x0041..=0x005a|0x0061..=0x007a|0x0410..=0x044f|0x0401|0x0451)
}
impl Token {
    fn clear(&mut self){
        self.units.fill(0);self.len=0;self.valid=false;
    }
    fn start(&mut self){self.clear();self.valid=true;}
    fn push(&mut self,u:u16)->bool {
        // Reserve one unit for the explicit boundary. No arbitrary scripts,
        // surrogate halves, controls, numbers or pasted strings in this lab.
        if !self.valid||!letter(u)||self.len>=CAPACITY-1{self.clear();return false}
        self.units[self.len]=u;self.len+=1;true
    }
    // Exactly one internal delimiter, from a delivered tagged lab space.
    fn join(&mut self)->bool {
        if !self.valid||self.len==0||self.len>=CAPACITY-2||self.units[..self.len].contains(&32){self.clear();return false}
        self.units[self.len]=32;self.len+=1;true
    }
    fn backspace(&mut self)->bool {
        if !self.valid||self.len==0||self.units[self.len-1]==32{self.clear();return false}
        self.len-=1;self.units[self.len]=0;true
    }
    fn finish(&mut self,out:&mut [u16])->usize {
        if !self.valid||self.len==0||self.units[self.len-1]==32||out.len()<=self.len {self.clear();return 0}
        let n=self.len+1;
        out[..self.len].copy_from_slice(&self.units[..self.len]);
        out[self.len]=b' ' as u16;
        self.clear();n
    }
}
impl Drop for Token {fn drop(&mut self){self.clear();}}

#[cfg(feature="wire")]
mod wire {
    use super::*;
    fn with<T>(p:*mut Token,default:T,f:impl FnOnce(&mut Token)->T)->T{
        // Only a live handle created by lab_token_new on the fixture thread.
        match unsafe{p.as_mut()}{Some(t)=>f(t),None=>default}
    }
    #[no_mangle] pub extern "C" fn lab_token_new()->*mut Token{Box::into_raw(Box::new(Token::default()))}
    #[no_mangle] pub unsafe extern "C" fn lab_token_free(p:*mut Token){
        if !p.is_null(){drop(unsafe{Box::from_raw(p)});}
    }
    #[no_mangle] pub extern "C" fn lab_token_start(p:*mut Token){with(p,(),|t|t.start());}
    #[no_mangle] pub extern "C" fn lab_token_clear(p:*mut Token){with(p,(),|t|t.clear());}
    #[no_mangle] pub extern "C" fn lab_token_push(p:*mut Token,u:u16)->u8{with(p,0,|t|t.push(u) as u8)}
    #[no_mangle] pub extern "C" fn lab_token_join(p:*mut Token)->u8{with(p,0,|t|t.join() as u8)}
    #[no_mangle] pub extern "C" fn lab_token_backspace(p:*mut Token)->u8{with(p,0,|t|t.backspace() as u8)}
    #[no_mangle] pub unsafe extern "C" fn lab_token_finish(p:*mut Token,out:*mut u16,cap:u32)->u32{
        if out.is_null()||cap==0||cap>CAPACITY as u32{return 0}
        let dst=unsafe{std::slice::from_raw_parts_mut(out,cap as usize)};
        with(p,0,|t|t.finish(dst) as u32)
    }
}
#[cfg(test)]
mod tests{
    use super::*;
    #[test] fn letters_backspace_and_boundary_are_bounded_and_one_shot(){
        let mut t=Token::default();t.start();
        for u in "ghbx".encode_utf16(){assert!(t.push(u))}
        assert!(t.backspace());for u in "dtn".encode_utf16(){assert!(t.push(u))}
        let mut out=[0u16;CAPACITY];let n=t.finish(&mut out);
        assert_eq!(String::from_utf16(&out[..n]).unwrap(),"ghbdtn ");
        assert_eq!(t.finish(&mut out),0);assert!(t.units.iter().all(|u|*u==0));
    }
    #[test] fn one_internal_delimiter_is_explicit_and_never_extends_to_a_third_word(){
        let mut t=Token::default();let mut out=[0u16;CAPACITY];
        t.start();for u in "здра".encode_utf16(){assert!(t.push(u))}
        assert!(t.join());for u in "вствуйте".encode_utf16(){assert!(t.push(u))}
        let n=t.finish(&mut out);assert_eq!(String::from_utf16(&out[..n]).unwrap(),"здра вствуйте ");
        t.start();assert!(!t.join());
        t.start();assert!(t.push(65));assert!(t.join());assert_eq!(t.finish(&mut out),0);
        t.start();assert!(t.push(65));assert!(t.join());assert!(t.push(66));assert!(!t.join());
        assert_eq!(t.finish(&mut out),0);
        t.start();assert!(t.push(65));assert!(t.join());assert!(!t.backspace());assert_eq!(t.finish(&mut out),0);
    }
    #[test] fn overflow_and_unknown_units_discard_everything(){
        let mut t=Token::default();t.start();
        for _ in 0..79{assert!(t.push(b'a' as u16))}
        assert!(!t.push(b'a' as u16));assert!(t.units.iter().all(|u|*u==0));
        let mut out=[0;CAPACITY];assert_eq!(t.finish(&mut out),0);
        for u in [0xD800,0,32,49,10,0x3042]{
            t.start();assert!(t.push(0x041f));assert!(!t.push(u));
            assert_eq!(t.finish(&mut out),0);assert!(t.units.iter().all(|x|*x==0));
        }
    }
    #[test] fn explicit_ru_and_english_letters_finish_without_stale_prefix(){
        let mut t=Token::default();let mut out=[0;CAPACITY];
        t.start();assert!(t.push(b'x' as u16));t.clear();t.start();
        for u in "зелёный".encode_utf16(){assert!(t.push(u))}
        let n=t.finish(&mut out);assert_eq!(String::from_utf16(&out[..n]).unwrap(),"зелёный ");
        t.start();assert!(!t.backspace());assert_eq!(t.finish(&mut out),0);
    }
}
