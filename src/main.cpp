#include "rflink/crc32.hpp"
#include "rflink/link_pipeline.hpp"

#include <array>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

void print_usage(const char* prog) {
    std::cout << "Usage:\n"
              << "  " << prog << " bench [--bits N] [--threads T]\n"
              << "  " << prog << " send <input_file> <output_file> [--ebn0 DB] [--jam-channels K]\n";
}

int cmd_bench(int argc, char** argv) {
    std::size_t bits = 200000;
    unsigned threads = std::thread::hardware_concurrency();
    if (threads == 0) {
        threads = 4;
    }

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--bits" && i + 1 < argc) {
            bits = static_cast<std::size_t>(std::stoull(argv[++i]));
        } else if (arg == "--threads" && i + 1 < argc) {
            threads = static_cast<unsigned>(std::stoul(argv[++i]));
        } else {
            std::cerr << "Unknown option: " << arg << '\n';
            return EXIT_FAILURE;
        }
    }

    constexpr std::array<double, 6> kSnrPoints{0.0, 2.0, 4.0, 6.0, 8.0, 10.0};
    const auto results = rflink::run_ber_benchmark(
        kSnrPoints, bits, rflink::Modulation::Qpsk, threads);

    std::cout << "QPSK AWGN Monte Carlo BER (" << bits << " bits/point, "
              << threads << " threads)\n";
    std::cout << "--------------------------------------------------------------\n";
    std::cout << "Eb/N0 (dB) | Theoretical BER | Uncoded QPSK  | Hamming(8,4)+Int\n";
    std::cout << "--------------------------------------------------------------\n";

    for (const auto& pt : results) {
        std::cout << std::setw(10) << std::fixed << std::setprecision(1) << pt.eb_n0_db << " | "
                  << std::setw(15) << std::scientific << std::setprecision(4) << pt.theoretical_ber << " | "
                  << std::setw(13) << pt.uncoded_ber << " | "
                  << std::setw(15) << pt.coded_ber << '\n';
    }
    std::cout << "--------------------------------------------------------------\n\n";

    std::vector<std::uint8_t> sample(2048);
    for (std::size_t i = 0; i < sample.size(); ++i) {
        sample[i] = static_cast<std::uint8_t>((i * 73 + 19) & 0xFFu);
    }

    rflink::LinkConfig cfg;
    cfg.eb_n0_db = 9.0;
    cfg.fhss_channels = 64;
    cfg.jammed_fhss_channels = {5, 19, 37, 52};
    cfg.fhss_jammer_js_db = 16.0;
    cfg.multipath_taps = {
        {0, rflink::Symbol(0.95, 0.08)},
        {1, rflink::Symbol(0.32, -0.20)},
    };

    const auto stats = rflink::simulate_link_transfer(sample, cfg);
    std::cout << "Hostile Link Simulation (2048 B, QPSK + FHSS-64 + 4 Jammed Bands + Multipath ISI)\n";
    std::cout << "  Delivered     : " << (stats.success ? "OK (100% match)" : "FAILED") << '\n'
              << "  Frames        : " << stats.total_frames << '\n'
              << "  Transmissions : " << stats.total_transmissions
              << " (ARQ retries: " << stats.retransmissions << ")\n"
              << "  FEC Corrected : " << stats.fec_corrected_bits << " bits\n"
              << "  CRC Drops     : " << stats.crc_failures << '\n';

    return stats.success ? EXIT_SUCCESS : EXIT_FAILURE;
}

int cmd_send(int argc, char** argv) {
    if (argc < 4) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    const std::string in_path = argv[2];
    const std::string out_path = argv[3];
    double ebn0 = 9.0;
    std::size_t jam_count = 4;

    for (int i = 4; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--ebn0" && i + 1 < argc) {
            ebn0 = std::stod(argv[++i]);
        } else if (arg == "--jam-channels" && i + 1 < argc) {
            jam_count = static_cast<std::size_t>(std::stoull(argv[++i]));
        } else {
            std::cerr << "Unknown option: " << arg << '\n';
            return EXIT_FAILURE;
        }
    }

    std::ifstream in_file(in_path, std::ios::binary);
    if (!in_file) {
        std::cerr << "Failed to open input file: " << in_path << '\n';
        return EXIT_FAILURE;
    }
    const std::vector<std::uint8_t> payload(
        (std::istreambuf_iterator<char>(in_file)),
        std::istreambuf_iterator<char>());

    rflink::LinkConfig cfg;
    cfg.eb_n0_db = ebn0;
    cfg.fhss_channels = 64;
    cfg.fhss_jammer_js_db = 16.0;
    for (std::size_t c = 0; c < jam_count && c < cfg.fhss_channels; ++c) {
        cfg.jammed_fhss_channels.push_back((c * 13 + 5) % cfg.fhss_channels);
    }
    cfg.multipath_taps = {
        {0, rflink::Symbol(0.95, 0.05)},
        {1, rflink::Symbol(0.30, -0.18)},
    };

    const auto stats = rflink::simulate_link_transfer(payload, cfg);
    if (!stats.success) {
        std::cerr << "Link transfer failed to converge within ARQ tick limit\n";
        return EXIT_FAILURE;
    }

    std::ofstream out_file(out_path, std::ios::binary);
    if (!out_file) {
        std::cerr << "Failed to open output file: " << out_path << '\n';
        return EXIT_FAILURE;
    }
    out_file.write(reinterpret_cast<const char*>(stats.received_bytes.data()),
                   static_cast<std::streamsize>(stats.received_bytes.size()));

    const std::uint32_t tx_crc = rflink::crc32(payload);
    const std::uint32_t rx_crc = rflink::crc32(stats.received_bytes);

    std::cout << "Transferred " << payload.size() << " bytes -> " << out_path << '\n'
              << "  CRC-32        : 0x" << std::hex << std::uppercase << rx_crc
              << (tx_crc == rx_crc ? " (verified)" : " (MISMATCH)") << std::dec << '\n'
              << "  Frames        : " << stats.total_frames
              << " (TX: " << stats.total_transmissions
              << ", ARQ retries: " << stats.retransmissions << ")\n"
              << "  FEC Corrected : " << stats.fec_corrected_bits << " bits\n";

    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    const std::string subcmd = argv[1];
    if (subcmd == "bench") {
        return cmd_bench(argc, argv);
    }
    if (subcmd == "send") {
        return cmd_send(argc, argv);
    }

    print_usage(argv[0]);
    return EXIT_FAILURE;
}
