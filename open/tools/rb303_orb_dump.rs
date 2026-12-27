// Drives one Tb303 from a script on stdin; writes f32 LE samples to stdout.
// K idx val | ON semis acc slide | OFF | R nblocks | T (dump tables to stderr-file)
use std::io::{Read, Write};
use orb_engine::frame::{BlockContext, ChannelDevice};
use orb_engine::tables::Tables;
use orb_engine::tb303::*;
fn main() {
    let t = Tables::new();
    let mut v = Tb303::new();
    v.vintage = false;
    let mut s = String::new();
    std::io::stdin().read_to_string(&mut s).unwrap();
    let mut out = std::io::stdout().lock();
    let knobmap = [TUNE, CUTOFF, RESONANCE, ENVMOD, DECAY, ACCENT, WAVEFORM];
    for line in s.lines() {
        let w: Vec<&str> = line.split_whitespace().collect();
        if w.is_empty() { continue; }
        match w[0] {
            "K" => { let i: usize = w[1].parse().unwrap(); v.live[knobmap[i]] = w[2].parse().unwrap(); }
            "ON" => { let semis: i32 = w[1].parse().unwrap(); let acc: u8 = w[2].parse().unwrap(); let sl: u8 = w[3].parse().unwrap();
                      let note = semis.rem_euclid(12); let q = (semis - note) / 12;
                      v.note_on([note as u8, sl, acc, q.max(0) as u8, (-q).max(0) as u8, 0]); }
            "OFF" => v.note_off(),
            "R" => { let n: usize = w[1].parse().unwrap();
                for _ in 0..n { let mut b = [0f32; 64];
                    let ctx = BlockContext { tables: &t, meter_index: 0, tempo: 120000, tick: 0, stack_word: None };
                    v.process(&mut b, &ctx);
                    for x in b { out.write_all(&x.to_le_bytes()).unwrap(); } } }
            "T" => { let mut f = std::fs::File::create("/tmp/rbt/tables.bin").unwrap();
                for x in t.tb303_pitch.iter() { f.write_all(&x.to_le_bytes()).unwrap(); }
                for r in t.tb303_filter.iter() { for e in r.iter() { for x in e { f.write_all(&x.to_le_bytes()).unwrap(); } } }
                for x in [t.tb303_smoother.a, t.tb303_smoother.b2, t.tb303_smoother.g] { f.write_all(&x.to_le_bytes()).unwrap(); } }
            _ => panic!("bad line {line}"),
        }
    }
}
