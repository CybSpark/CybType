use cybtype_core::{suggest,Personal};
use std::hint::black_box;
use std::time::Instant;
fn main(){
 let empty=Personal::default();let mut full=Personal::default();
 for i in 0..512{
   let suffix=format!("{}{}{}",(b'a'+(i/676) as u8) as char,(b'a'+((i/26)%26) as u8) as char,(b'a'+(i%26) as u8) as char);
   assert!(full.add_word(&format!("custom{suffix}")));
   assert!(full.add_exception(&format!("except{suffix}")));
   assert!(full.add_shortcut(&format!("key{suffix}"),"expanded"));
 }
 let inputs=["про","здр","докум","досто","проце","прив","security","key","pre","con","cust","customa","except","NOT","unknown","a@b"];
 for (name,personal) in [("empty",&empty),("full-512-each",&full)]{
   let mut times=[0f64;5];
   for t in &mut times{
     let start=Instant::now();
     for i in 0..200_000{black_box(suggest(black_box(inputs[i%inputs.len()]),personal));}
     *t=start.elapsed().as_secs_f64();
   }
   times.sort_by(f64::total_cmp);
   println!("{name}: median of 5 x 200000 synthetic prefix suggestions: {:.1} ns/op; {:.0} operations/s",times[2]*1e9/200000.,200000./times[2]);
 }
}
