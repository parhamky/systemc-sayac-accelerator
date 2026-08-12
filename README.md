# SAYAC FIR Accelerator Project

This SystemC coursework extends SAYAC with a 31-tap Q1.15 FIR accelerator,
a dedicated FIR DMA, and processor-bracketed C workloads. Phase 2 uses the
supplied wired SAYAC Bus; Phase 3 provides the equivalent abstract-channel
model. The default workflow processes the first 0.5 second of `data/noisy.wav`
(22,050 mono samples at 44.1 kHz).

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DSYSTEMC_ROOT=/path/to/systemc
cmake --build build --parallel
```

Individual build groups are available:

```bash
make phase2
make phase3
make software
make tools
```

## Prepare input

The default converter automatically selects exactly the first 0.5 second:

```bash
make input
```

The generated input is `build/work/noisy.txt` with 22,050 samples.

## Run Phase 2 — Original wired SAYAC Bus

Each command is an independent processor workload:

```bash
make phase2-filter
make phase2-double
make phase2-half
```

## Run Phase 3 — Abstract Communication Channel

```bash
make phase3-filter
make phase3-double
make phase3-half
```

Generate all Phase 2 and Phase 3 outputs and verify their exact equality:

```bash
make outputs
```

## Tests

Run the complete regression, independent FIR reference, phase equivalence,
count checks, and WAV/TXT comparisons:

```bash
make regression
```

Focused subsets:

```bash
make unit-tests
make integration-tests
make equivalence-tests
```

## Results

- `results/clean.wav` and `clean.txt`: 22,050 filtered samples
- `results/clean_2x.wav` and `clean_2x.txt`: 11,025 samples
- `results/clean_0_5x.wav` and `clean_0_5x.txt`: 44,100 samples

All WAV files are mono, signed 16-bit PCM at 44.1 kHz.

## Documentation

- `docs/final_report.pdf`
- `docs/system_architecture.pdf`
