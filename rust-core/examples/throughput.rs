use cybtype_core::{correct_boundary, Mode, Personal};
use std::hint::black_box;
use std::time::Instant;

fn main() {
    let empty=Personal::default();
    let mut full=Personal::default();
    for i in 0..512 {
        let suffix=format!("{}{}{}",(b'a'+(i/676) as u8) as char,(b'a'+((i/26)%26) as u8) as char,(b'a'+(i%26) as u8) as char);
        assert!(full.add_word(&format!("custom{suffix}")));
        assert!(full.add_exception(&format!("except{suffix}")));
        assert!(full.add_shortcut(&format!("key{suffix}"),"expanded"));
    }
    let inputs=["ghbdtn ","здра вствуйте ","знаю что ","keyboard ","ПРивет ",
        "test@example.org ","customaaa ","customatj ","exceptaaa ","exceptatj ","keyaaa ","keyatj ","unknown "];
    let iterations=200_000u32;
    for (name, rules) in [("empty",&empty),("full-512-each",&full)] {
        for mode in [Mode::Smart,Mode::Lite] {
            let mut timings=[0.0;5];
            for time in &mut timings {
                let start=Instant::now();
                for i in 0..iterations {
                    black_box(correct_boundary(black_box(inputs[i as usize%inputs.len()]),mode,rules));
                }
                *time=start.elapsed().as_secs_f64();
            }
            timings.sort_by(f64::total_cmp);
            let seconds=timings[2];
            println!("{name} {mode:?}: median of 5 x {iterations} synthetic corrections: {:.1} ns/op; {:.0} operations/s",
                seconds*1e9/f64::from(iterations),f64::from(iterations)/seconds);
        }
    }
}
