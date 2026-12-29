// One fresh process per sample; measure only first synthetic engine calls.
// Parent workflow alternates exact baseline and candidate, not process latency.
use cybtype_core::{correct_initial_boundary, Mode, Personal};
use std::{hint::black_box,time::Instant};
fn main() {
    let personal=Personal::default();
    let before=Instant::now();
    for input in ["accdess ", "unde rstand ", "docment ", "ghbdtn ", "computerr ", "pepole "] {
        black_box(correct_initial_boundary(black_box(input),Mode::Smart,&personal));
    }
    println!("{}",before.elapsed().as_nanos());
}
