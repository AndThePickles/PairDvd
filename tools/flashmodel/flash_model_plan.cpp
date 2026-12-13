#include "flash_model.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace flashmodel {

ApplyReport Device::apply_plan(const std::vector<SectorUpdate>& updates,
                               std::size_t max_attempts) {
    ApplyReport report;
    if (updates.empty() || max_attempts == 0) {
        report.result = {Status::invalid_argument, Stage::preflight, 0, 0,
                         "plan must contain updates and at least one attempt"};
        return report;
    }

    // Snapshot and merge host-side ranges into complete physical erase blocks
    // before the first erase occurs.
    std::map<std::size_t, std::vector<std::uint8_t>> desired_blocks;
    for (const SectorUpdate& update : updates) {
        if (update.bytes.empty() || !range_valid(update.address, update.bytes.size())) {
            report.result = {Status::out_of_range, Stage::preflight, update.address, 0,
                             "plan contains an empty or out-of-range update"};
            return report;
        }
        const std::size_t end = update.address + update.bytes.size();
        const std::size_t first = (update.address / geometry_.erase_block_bytes) * geometry_.erase_block_bytes;
        const std::size_t last = ((end - 1) / geometry_.erase_block_bytes) * geometry_.erase_block_bytes;
        for (std::size_t block = first;; block += geometry_.erase_block_bytes) {
            if (desired_blocks.find(block) == desired_blocks.end()) {
                std::vector<std::uint8_t> snapshot;
                Result read_result = read(block, geometry_.erase_block_bytes, snapshot);
                if (!read_result) {
                    report.result = read_result;
                    return report;
                }
                desired_blocks.emplace(block, std::move(snapshot));
            }
            const std::size_t write_begin = std::max(update.address, block);
            const std::size_t write_end = std::min(end, block + geometry_.erase_block_bytes);
            auto& target = desired_blocks.at(block);
            std::copy(update.bytes.begin() + static_cast<std::ptrdiff_t>(write_begin - update.address),
                      update.bytes.begin() + static_cast<std::ptrdiff_t>(write_end - update.address),
                      target.begin() + static_cast<std::ptrdiff_t>(write_begin - block));
            if (block == last) break;
        }
    }

    for (const auto& entry : desired_blocks) {
        const std::size_t block = entry.first;
        const auto& desired = entry.second;
        Result last_error;
        bool completed = false;
        for (std::size_t attempt = 1; attempt <= max_attempts; ++attempt) {
            ++report.total_attempts;
            Result erased = erase_block(block);
            if (!erased) {
                erased.attempts = attempt;
                last_error = erased;
                continue;
            }
            Result programmed = program(block, desired.data(), desired.size());
            if (!programmed) {
                programmed.attempts = attempt;
                last_error = programmed;
                continue;
            }
            std::vector<std::uint8_t> actual;
            Result readback = read(block, geometry_.erase_block_bytes, actual);
            if (!readback) {
                readback.stage = Stage::verify;
                readback.attempts = attempt;
                last_error = readback;
                continue;
            }
            if (actual != desired) {
                last_error = {Status::verify_mismatch, Stage::verify, block, attempt,
                              "full physical erase block did not match preserved target image"};
                continue;
            }
            completed = true;
            break;
        }
        if (!completed) {
            report.result = last_error;
            return report; // stop immediately; later blocks remain untouched
        }
        ++report.completed_blocks;
    }
    report.result = {Status::ok, Stage::complete, 0, report.total_attempts,
                     "all affected physical erase blocks were preserved and verified"};
    return report;
}

void Device::inject_erase_failure_on_call(std::size_t absolute_call) noexcept {
    fail_erase_call_ = absolute_call;
}

void Device::inject_program_failure_on_call(std::size_t absolute_call) noexcept {
    fail_program_call_ = absolute_call;
}

std::uint32_t crc32(const std::uint8_t* data, std::size_t length) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

TransactionReport run_offline_transaction(Device& device,
                                           const TransferHeader& header,
                                           const std::vector<std::uint8_t>& payload,
                                           std::size_t max_attempts) {
    TransactionReport report;
    if (header.magic != kOfflineTransferMagic) {
        report.header = PhaseState::failed;
        report.result = {Status::bad_header, Stage::header_validation, 0, 0,
                         "offline descriptor magic is invalid"};
        return report;
    }
    if (header.payload_length != payload.size()) {
        report.header = PhaseState::failed;
        report.result = {Status::payload_length_mismatch, Stage::header_validation,
                         header.destination, 0, "descriptor length does not match payload"};
        return report;
    }
    if (crc32(payload.data(), payload.size()) != header.payload_crc32) {
        report.header = PhaseState::failed;
        report.result = {Status::payload_checksum_mismatch, Stage::header_validation,
                         header.destination, 0, "payload CRC32 does not match descriptor"};
        return report;
    }
    report.header = PhaseState::passed;

    ApplyReport applied = device.apply_plan({SectorUpdate{header.destination, payload}}, max_attempts);
    report.result = applied.result;
    switch (applied.result.stage) {
        case Stage::erase:
            report.erase = PhaseState::failed;
            break;
        case Stage::program:
            report.erase = PhaseState::passed;
            report.program = PhaseState::failed;
            break;
        case Stage::verify:
            report.erase = PhaseState::passed;
            report.program = PhaseState::passed;
            report.verify = PhaseState::failed;
            break;
        case Stage::complete:
            report.erase = PhaseState::passed;
            report.program = PhaseState::passed;
            report.verify = PhaseState::passed;
            break;
        default:
            break;
    }
    return report;
}

const char* to_string(Status status) noexcept {
    switch (status) {
        case Status::ok: return "ok";
        case Status::invalid_geometry: return "invalid_geometry";
        case Status::invalid_argument: return "invalid_argument";
        case Status::out_of_range: return "out_of_range";
        case Status::erase_alignment_error: return "erase_alignment_error";
        case Status::program_page_boundary_error: return "program_page_boundary_error";
        case Status::illegal_bit_transition: return "illegal_bit_transition";
        case Status::injected_erase_failure: return "injected_erase_failure";
        case Status::injected_program_failure: return "injected_program_failure";
        case Status::verify_mismatch: return "verify_mismatch";
        case Status::bad_header: return "bad_header";
        case Status::payload_length_mismatch: return "payload_length_mismatch";
        case Status::payload_checksum_mismatch: return "payload_checksum_mismatch";
    }
    return "unknown";
}

const char* to_string(Stage stage) noexcept {
    switch (stage) {
        case Stage::preflight: return "preflight";
        case Stage::header_validation: return "header_validation";
        case Stage::erase: return "erase";
        case Stage::program: return "program";
        case Stage::verify: return "verify";
        case Stage::complete: return "complete";
    }
    return "unknown";
}

} // namespace flashmodel
