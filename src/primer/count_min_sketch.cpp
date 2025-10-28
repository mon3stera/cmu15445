//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// count_min_sketch.cpp
//
// Identification: src/primer/count_min_sketch.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "primer/count_min_sketch.h"

#include <queue>
#include <stdexcept>
#include <string>

namespace bustub {

/**
 * Constructor for the count-min sketch.
 *
 * @param width The width of the sketch matrix.
 * @param depth The depth of the sketch matrix.
 * @throws std::invalid_argument if width or depth are zero.
 */
template <typename KeyType>
CountMinSketch<KeyType>::CountMinSketch(uint32_t width, uint32_t depth) : width_(width), depth_(depth) {
  if (!width_ || !depth_) {
    throw std::invalid_argument("???");
  }

  /** @TODO(student) Implement this function! */
  this->InitMatrix();

  /** @fall2025 PLEASE DO NOT MODIFY THE FOLLOWING */
  // Initialize seeded hash functions
  hash_functions_.reserve(depth_);
  for (size_t i = 0; i < depth_; i++) {
    hash_functions_.push_back(this->HashFunction(i));
  }
}

template <typename KeyType>
CountMinSketch<KeyType>::CountMinSketch(CountMinSketch &&other) noexcept
    : width_(other.width_), depth_(other.depth_), hash_functions_(), matrix(std::move(other.matrix)) {
  hash_functions_.reserve(depth_);
  for (size_t i = 0; i < depth_; i++) {
    hash_functions_.push_back(this->HashFunction(i));
  }

  other.width_ = 0;
  other.depth_ = 0;
  other.hash_functions_.clear();
  other.matrix.clear();
}

template <typename KeyType>
auto CountMinSketch<KeyType>::operator=(CountMinSketch &&other) noexcept -> CountMinSketch & {
  if (this == &other) {
    return *this;
  }

  width_ = other.width_;
  depth_ = other.depth_;
  matrix = std::move(other.matrix);

  hash_functions_.clear();
  hash_functions_.reserve(depth_);
  for (size_t i = 0; i < depth_; i++) {
    hash_functions_.push_back(this->HashFunction(i));
  }

  other.width_ = 0;
  other.depth_ = 0;
  other.hash_functions_.clear();
  other.matrix.clear();

  return *this;
}

template <typename KeyType>
void CountMinSketch<KeyType>::Insert(const KeyType &item) {
  for (size_t i = 0; i < this->hash_functions_.size(); ++i) {
    auto hasher = this->hash_functions_[i];
    this->matrix[i][hasher(item)].fetch_add(1, std::memory_order_release);
  }
  /** @TODO(student) Implement this function! */
}

template <typename KeyType>
void CountMinSketch<KeyType>::Merge(const CountMinSketch<KeyType> &other) {
  if (width_ != other.width_ || depth_ != other.depth_) {
    throw std::invalid_argument("Incompatible CountMinSketch dimensions for merge.");
  }

  for (size_t i = 0; i < depth_; ++i) {
    for (size_t j = 0; j < width_; ++j) {
      this->matrix[i][j].fetch_add(other.matrix[i][j].load(std::memory_order_acquire), std::memory_order_release);
    }
  }
  /** @TODO(student) Implement this function! */
}

template <typename KeyType>
auto CountMinSketch<KeyType>::Count(const KeyType &item) const -> uint32_t {
  auto result = 0x7fffffffU;
  for (size_t i = 0; i < this->hash_functions_.size(); ++i) {
    auto hasher = this->hash_functions_[i];
    result = std::min(result, this->matrix[i][hasher(item)].load(std::memory_order_acquire));
  }
  if (result == 0x7fffffff) {
    result = 0;
  }
  return result;
}

template <typename KeyType>
void CountMinSketch<KeyType>::Clear() {
  this->InitMatrix();
}

template <typename KeyType>
auto CountMinSketch<KeyType>::TopK(uint16_t k, const std::vector<KeyType> &candidates)
    -> std::vector<std::pair<KeyType, uint32_t>> {
  std::priority_queue<std::pair<uint32_t, KeyType>> pq;

  for (auto e : candidates) {
    pq.push({this->Count(e), e});
  }

  std::vector<std::pair<KeyType, uint32_t>> result;
  for (size_t _ = 0; _ < k; ++_) {
    auto top = pq.top();
    pq.pop();
    result.push_back({top.second, top.first});
  }

  /** @TODO(student) Implement this function! */
  return result;
}

// Explicit instantiations for all types used in tests
template class CountMinSketch<std::string>;
template class CountMinSketch<int64_t>;  // For int64_t tests
template class CountMinSketch<int>;      // This covers both int and int32_t
}  // namespace bustub
