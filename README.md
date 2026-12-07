# RFLink

Spread-spectrum wireless link and baseband transceiver simulator written in C++20 without external DSP or networking dependencies. Built to model the end-to-end physical and data-link layers of a tactical wireless link over noisy, multipath, and jammed channels.

## Modules

- **Bit Packing & Framing (`bit_buffer`, `crc32`, `frame`)**: MSB-first packed bit buffer, compile-time IEEE 802.3 CRC-32 lookup table, and binary link frames (`32-bit sync word`, frame type, `16-bit` sequence number, payload length, payload, and `32-bit` FCS).
- **Forward Error Correction (`hamming`, `interleaver`)**: Extended Hamming `(8,4)` SEC-DED encoder/decoder paired with an `m x n` matrix block interleaver to scatter burst errors across independent codewords.
- **Baseband Modulation (`modulation`)**: Unit-energy BPSK and Gray-coded QPSK I/Q constellation mapping and hard-decision slicing (`std::complex<double>`).
- **Spread Spectrum (`lfsr`, `spread`)**: Configurable Fibonacci LFSR maximal-length PN generator, DSSS spreading/despreading, orthogonal Walsh-Hadamard multi-user CDMA, and slow/fast FHSS frequency hopping.
- **Channel & Electronic Warfare Models (`channel`)**: Calibrated complex AWGN (`Eb/N0`), causal tapped-delay-line multipath ISI with decision-feedback equalization (DFE), continuous-wave tone jamming, and partial-band FHSS subband jamming.
- **Link Recovery & Pipeline (`arq`, `link_pipeline`)**: Selective-repeat sliding-window ARQ (`ACK`/`NAK` fast retransmit + timeout recovery), end-to-end binary file transfer simulation, and multithreaded (`std::thread`) Monte Carlo BER benchmarking.

## Build & Test

Requires a C++20 compiler and CMake 3.20+.

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## CLI Usage

Run the multithreaded AWGN Monte Carlo BER sweep and hostile link simulation:

```bash
./build/rflink_cli bench --bits 200000 --threads 8
```

Example output:

```text
QPSK AWGN Monte Carlo BER (200000 bits/point, 8 threads)
--------------------------------------------------------------
Eb/N0 (dB) | Theoretical BER | Uncoded QPSK  | Hamming(8,4)+Int
--------------------------------------------------------------
       0.0 |      7.8650e-02 |    7.8090e-02 |      3.5975e-02
       2.0 |      3.7506e-02 |    3.7840e-02 |      9.1650e-03
       4.0 |      1.2501e-02 |    1.2540e-02 |      1.0600e-03
       6.0 |      2.3883e-03 |    2.4450e-03 |      2.5000e-05
       8.0 |      1.9091e-04 |    1.7000e-04 |      0.0000e+00
      10.0 |      3.8721e-06 |    0.0000e+00 |      0.0000e+00
--------------------------------------------------------------

Hostile Link Simulation (2048 B, QPSK + FHSS-64 + 4 Jammed Bands + Multipath ISI)
  Delivered     : OK (100% match)
  Frames        : 32
  Transmissions : 145 (ARQ retries: 113)
  FEC Corrected : 4174 bits
  CRC Drops     : 113
```

Transmit an arbitrary binary file across the simulated FHSS + multipath + jammed link and verify CRC-32 integrity:

```bash
./build/rflink_cli send input.png output.png --ebn0 9.0 --jam-channels 4
```
