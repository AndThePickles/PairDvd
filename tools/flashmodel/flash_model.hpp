#pragma once

// Offline, generic NOR-flash behavior model.
// Intentionally contains no Xbox, Hitachi, SCSI, ATA, or vendor command implementation.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace flashmodel {
struct Geometry {
    std::size_t capacity_bytes{};
    std::size_t erase_block_bytes{};
    std::size_t program_page_bytes{};
    std::uint8_t erased_value{0xFF};
    bool valid() const noexcept;
};

enum class Status {
    ok, invalid_geometry, invalid_argument, out_of_range,
    erase_alignment_error, program_page_boundary_error,
    illegal_bit_transition, injected_erase_failure,
    injected_program_failure, verify_mismatch, bad_header,
    payload_length_mismatch, payload_checksum_mismatch
};
enum class Stage { preflight, header_validation, erase, program, verify, complete };
enum class PhaseState { not_run, passed, failed };

struct Result {
    Status status{Status::ok};
    Stage stage{Stage::complete};
    std::size_t address{};
    std::size_t attempts{};
    std::string detail;
    explicit operator bool() const noexcept { return status == Status::ok; }
};
struct SectorUpdate {
    std::size_t address{};
    std::vector<std::uint8_t> bytes;
};
struct ApplyReport {
    Result result;
    std::size_t completed_blocks{};
    std::size_t total_attempts{};
};
struct TransferHeader {
    std::uint32_t magic{};
    std::uint32_t destination{};
    std::uint32_t payload_length{};
    std::uint32_t payload_crc32{};
};
struct TransactionReport {
    PhaseState header{PhaseState::not_run};
    PhaseState erase{PhaseState::not_run};
    PhaseState program{PhaseState::not_run};
    PhaseState verify{PhaseState::not_run};
    Result result;
};

// Invented test-harness tag, not a drive protocol value.
constexpr std::uint32_t kOfflineTransferMagic = 0x4D53464Cu;

class Device {
public:
    explicit Device(Geometry geometry);
    const Geometry& geometry() const noexcept { return geometry_; }
    std::size_t erase_calls() const noexcept { return erase_calls_; }
    std::size_t program_page_calls() const noexcept { return program_page_calls_; }

    Result read(std::size_t address, std::size_t length, std::vector<std::uint8_t>& out) const;
    Result erase_block(std::size_t block_address);
    Result program(std::size_t address, const std::uint8_t* data, std::size_t length);
    Result unsafe_partial_block_update(std::size_t address, const std::vector<std::uint8_t>& bytes);
    ApplyReport apply_plan(const std::vector<SectorUpdate>& updates, std::size_t max_attempts = 1);
    void inject_erase_failure_on_call(std::size_t absolute_call) noexcept;
    void inject_program_failure_on_call(std::size_t absolute_call) noexcept;

private:
    Result program_page(std::size_t address, const std::uint8_t* data, std::size_t length);
    bool range_valid(std::size_t address, std::size_t length) const noexcept;
    Geometry geometry_;
    std::vector<std::uint8_t> bytes_;
    std::size_t erase_calls_{};
    std::size_t program_page_calls_{};
    std::optional<std::size_t> fail_erase_call_;
    std::optional<std::size_t> fail_program_call_;
};

std::uint32_t crc32(const std::uint8_t* data, std::size_t length) noexcept;
TransactionReport run_offline_transaction(Device& device, const TransferHeader& header,
                                           const std::vector<std::uint8_t>& payload,
                                           std::size_t max_attempts = 1);
const char* to_string(Status status) noexcept;
const char* to_string(Stage stage) noexcept;
} // namespace flashmodel
