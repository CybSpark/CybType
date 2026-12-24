use cybtype_core::{correct_boundary, Mode, Personal};
use std::hint::black_box;
use std::time::Instant;

fn main() {
    let rules = Personal::default();
    let cases = ["ghbdtn ", "здра вствуйте ", "знаю что ", "keyboard ", "ПРивет ", "test@example.org "];
    let iterations=100_000u32;
    for mode in [Mode::Smart,Mode::Lite] {
        let start=Instant::now();
        for i in 0..iterations {
            black_box(correct_boundary(black_box(cases[i as usize%cases.len()]),mode,&rules));
        }
        let seconds=start.elapsed().as_secs_f64();
        println!("{mode:?}: {iterations} synthetic corrections in {seconds:.4}s; {:.0} operations/s",f64::from(iterations)/seconds);
    }
}
