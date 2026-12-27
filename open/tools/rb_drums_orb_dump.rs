// SPDX-License-Identifier: GPL-3.0-only
// Drives OpenRB-338's Tr808 or Tr909 from a script on stdin; writes f32 LE samples to stdout. For
// tests/host/run_rbdrums.sh: put it in crates/orb-engine/examples/ and build it there
// (cargo build --release -p orb-engine --example rb_drums_orb_dump).
//   rb_drums_orb_dump 808|909 SAMPLES.raw LENGTHS   (int16 LE, one after another; "n n n ...")
//   P index value (the live parameter block) | ON gm-note velocity | R blocks
use orb_engine::frame::{BlockContext, ChannelDevice};
use orb_engine::process::ProcessState;
use orb_engine::samples::{COUNT, Sample, SampleSet};
use orb_engine::tables::Tables;
use orb_engine::{tr808::Tr808, tr909::Tr909};
use std::io::{Read, Write};
use std::sync::Arc;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let raw = std::fs::read(&a[2]).unwrap();
    let raw: Vec<i16> = raw.chunks_exact(2).map(|b| i16::from_le_bytes([b[0], b[1]])).collect();
    let (mut at, mut v) = (0, Vec::new());
    for n in std::fs::read_to_string(&a[3]).unwrap().split_whitespace() {
        let n: usize = n.parse().unwrap();
        // the DLL's start-up sound sits between the two kits (resource 1024)
        if v.len() == 24 { v.push(Sample::from_audio(&[0; 4])); }
        v.push(Sample::from_audio(&raw[at..at + n]));
        at += n;
    }
    assert_eq!(v.len(), COUNT);
    let set = Arc::new(SampleSet::from_samples(v));
    let t = Tables::new();
    let mut d8 = Tr808::new(set.clone(), ProcessState::new());
    let mut d9 = Tr909::new(set, ProcessState::new());
    let nine = a[1] == "909";
    let mut s = String::new();
    std::io::stdin().read_to_string(&mut s).unwrap();
    let mut out = std::io::BufWriter::new(std::io::stdout().lock());
    for line in s.lines() {
        let w: Vec<&str> = line.split_whitespace().collect();
        let n = |i: usize| w[i].parse::<usize>().unwrap();
        match w[0] {
            "P" => if nine { d9.live[n(1)] = n(2) as u8 } else { d8.live[n(1)] = n(2) as u8 },
            "ON" => if nine { d9.key_on(n(1) as u8, n(2) as u8) } else { d8.key_on(n(1) as u8, n(2) as u8) },
            "R" => for _ in 0..n(1) {
                let mut b = [0f32; 64];
                let ctx = BlockContext { tables: &t, meter_index: 0, tempo: 120000, tick: 0, stack_word: None };
                if nine { d9.process(&mut b, &ctx) } else { d8.process(&mut b, &ctx) }
                for x in b { out.write_all(&x.to_le_bytes()).unwrap(); }
            },
            _ => panic!("bad line {line}"),
        }
    }
}
