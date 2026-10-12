#ifndef BYTE_UTILS_H
#define BYTE_UTILS_H

#include <cstddef>
#include <cstdint>

inline constexpr std::uint32_t LOW_16_BITS = 0xFFFF;

template <typename T>
inline void putToBuffer(std::uint8_t *buffer, std::size_t &currentByte, T value) {
  for (int byte = sizeof(T) - 1; byte >= 0; byte --) {
    buffer[currentByte + byte] = static_cast<std::uint8_t>(value & 0xFF);
    value >>= 8;
  }
  currentByte += sizeof(T);
}

template <typename T>
inline void getFromBuffer(const std::uint8_t *buffer, std::size_t &currentByte, T &value) {
  value = 0;
  for (std::size_t byte = 0; byte < sizeof(T); byte ++) {
    value = static_cast<T>((value << 8) | buffer[currentByte + byte]);
  }
  currentByte += sizeof(T);
}

inline std::uint32_t addToSum(std::uint32_t sum, const std::uint8_t *buffer, std::size_t length) {
  for (std::size_t i = 0; i < length; i += 2) {
    std::uint16_t word = (buffer[i] << 8) + (i + 1 < length ? buffer[i + 1] : 0);
    sum += word;
  }
  return sum;
}

inline std::uint16_t foldSum(std::uint32_t sum) {
  while (sum >> 16) {
    sum = (sum & LOW_16_BITS) + (sum >> 16);
  }
  return static_cast<std::uint16_t>(sum);
}

#endif // BYTE_UTILS_H
