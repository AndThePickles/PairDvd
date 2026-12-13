#include "flash_model.hpp"

#include <algorithm>
#include <stdexcept>

namespace flashmodel {

bool Geometry::valid() const noexcept {
    return capacity_bytes != 0 && erase_block_bytes != 0 &&
           program_page_bytes != 0 && capacity_bytes % erase_block_bytes == 0 &&
           erase_block_bytes % program_page_bytes == 0;
}

Device::Device(Geometry geometry) : geometry_(geometry) {
    if (!geometry_.valid())
        throw std::invalid_argument("invalid flash geometry");
    bytes_.assign(geometry_.capacity_bytes, geometry_.erased_value);
}

bool Device::range_valid(std::size_t address, std::size_t length) const noexcept {
    return address <= bytes_.size() && length <= bytes_.size() - address;
}

Result Device::read(std::size_t address, std::size_t length,
                    std::vector<std::uint8_t>& out) const {
    if (!range_valid(address, length))
        return {Status::out_of_range, Stage::preflight, address, 0,
                "read exceeds simulated flash capacity"};
    out.assign(bytes_.begin() + static_cast<std::ptrdiff_t>(address),
               bytes_.begin() + static_cast<std::ptrdiff_t>(address + length));
    return {};
}

Result Device::erase_block(std::size_t block_address) {
    ++erase_calls_;
    if (block_address % geometry_.erase_block_bytes != 0)
        return {Status::erase_alignment_error, Stage::erase, block_address, 1,
                "erase address is not aligned to the configured erase block"};
    if (!range_valid(block_address, geometry_.erase_block_bytes))
        return {Status::out_of_range, Stage::erase, block_address, 1,
                "erase block exceeds simulated flash capacity"};
    if (fail_erase_call_ && erase_calls_ == *fail_erase_call_) {
        fail_erase_call_.reset();
        return {Status::injected_erase_failure, Stage::erase, block_address, 1,
                "one-shot injected erase failure"};
    }
    std::fill(bytes_.begin() + static_cast<std::ptrdiff_t>(block_address),
              bytes_.begin() + static_cast<std::ptrdiff_t>(block_address + geometry_.erase_block_bytes),
              geometry_.erased_value);
    return {};
}

Result Device::program_page(std::size_t address, const std::uint8_t* data,
                            std::size_t length) {
    ++program_page_calls_;
    if (data == nullptr || length == 0)
        return {Status::invalid_argument, Stage::program, address, 1,
                "program buffer is null or empty"};
    if (!range_valid(address, length))
        return {Status::out_of_range, Stage::program, address, 1,
                "program operation exceeds simulated flash capacity"};
    const std::size_t page_offset = address % geometry_.program_page_bytes;
    if (length > geometry_.program_page_bytes - page_offset)
        return {Status::program_page_boundary_error, Stage::program, address, 1,
                "program operation crosses a page boundary"};
    if (fail_program_call_ && program_page_calls_ == *fail_program_call_) {
        fail_program_call_.reset();
        return {Status::injected_program_failure, Stage::program, address, 1,
                "one-shot injected program failure"};
    }
    for (std::size_t i = 0; i < length; ++i) {
        const std::uint8_t old_value = bytes_[address + i];
        const std::uint8_t new_value = data[i];
        // NOR-style programming can clear bits, but cannot set them without erase.
        if ((old_value & new_value) != new_value)
            return {Status::illegal_bit_transition, Stage::program, address + i, 1,
                    "program operation attempts a zero-to-one bit transition"};
    }
    std::copy(data, data + length,
              bytes_.begin() + static_cast<std::ptrdiff_t>(address));
    return {};
}

Result Device::program(std::size_t address, const std::uint8_t* data,
                       std::size_t length) {
    if (data == nullptr || length == 0)
        return {Status::invalid_argument, Stage::program, address, 0,
                "program buffer is null or empty"};
    if (!range_valid(address, length))
        return {Status::out_of_range, Stage::program, address, 0,
                "program range exceeds simulated flash capacity"};
    std::size_t done = 0;
    std::size_t pages = 0;
    while (done < length) {
        const std::size_t current = address + done;
        const std::size_t page_offset = current % geometry_.program_page_bytes;
        const std::size_t chunk = std::min(length - done,
                                           geometry_.program_page_bytes - page_offset);
        Result result = program_page(current, data + done, chunk);
        ++pages;
        if (!result) {
            result.attempts = pages;
            return result;
        }
        done += chunk;
    }
    return {};
}

Result Device::unsafe_partial_block_update(
        std::size_t address, const std::vector<std::uint8_t>& bytes) {
    if (bytes.empty())
        return {Status::invalid_argument, Stage::preflight, address, 0,
                "update payload is empty"};
    if (!range_valid(address, bytes.size()))
        return {Status::out_of_range, Stage::preflight, address, 0,
                "update range exceeds simulated flash capacity"};
    const std::size_t end = address + bytes.size();
    const std::size_t first_block = (address / geometry_.erase_block_bytes) * geometry_.erase_block_bytes;
    const std::size_t last_block = ((end - 1) / geometry_.erase_block_bytes) * geometry_.erase_block_bytes;
    for (std::size_t block = first_block;; block += geometry_.erase_block_bytes) {
        Result erased = erase_block(block);
        if (!erased) return erased;
        const std::size_t write_begin = std::max(address, block);
        const std::size_t write_end = std::min(end, block + geometry_.erase_block_bytes);
        Result programmed = program(write_begin, bytes.data() + (write_begin - address),
                                    write_end - write_begin);
        if (!programmed) return programmed;
        if (block == last_block) break;
    }
    return {};
}

} // namespace flashmodel
