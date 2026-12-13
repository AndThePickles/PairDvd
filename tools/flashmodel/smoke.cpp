#include "flash_model.hpp"
#include <algorithm>
#include <map>
#include <stdexcept>
namespace flashmodel {
bool Geometry::valid() const noexcept {
  return capacity_bytes && erase_block_bytes && program_page_bytes &&
         capacity_bytes % erase_block_bytes == 0 &&
         erase_block_bytes % program_page_bytes == 0;
}
}