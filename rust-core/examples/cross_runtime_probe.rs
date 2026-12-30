// Test-only line protocol for the repository's synthetic/independently
// licensed bounded corpus. No user text, files, OS input or network access.
use cybtype_core::{correct_boundary, correct_noninitial_boundary, Mode, Personal};
use std::io::{self, BufRead, Write};

fn main() -> io::Result<()> {
    let input = io::stdin().lock();
    let mut output = io::BufWriter::new(io::stdout().lock());
    let personal = Personal::default();
    for line in input.lines() {
        let line = line?;
        let (route, raw) = line.split_once('\t').expect("synthetic mode/text row");
        let (mode,noninitial)=route.strip_suffix("-noninitial").map_or((route,false),|m|(m,true));
        let mode = match mode {
            "smart" => Mode::Smart,
            "lite" => Mode::Lite,
            "off" => Mode::Off,
            _ => panic!("invalid synthetic mode"),
        };
        assert!(raw.encode_utf16().count() <= 80);
        let value = (if noninitial{correct_noninitial_boundary(raw,mode,&personal)}else{correct_boundary(raw,mode,&personal)}).text;
        // Exact byte-safe output, no escaping or newline ambiguity.
        for b in value.bytes() {
            write!(output, "{b:02x}")?;
        }
        writeln!(output)?;
    }
    output.flush()
}
