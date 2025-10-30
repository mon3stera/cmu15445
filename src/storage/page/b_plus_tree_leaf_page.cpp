//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree_leaf_page.cpp
//
// Identification: src/storage/page/b_plus_tree_leaf_page.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include <sstream>

#include "common/exception.h"
#include "common/rid.h"
#include "storage/page/b_plus_tree_leaf_page.h"

namespace bustub {

/*****************************************************************************
 * HELPER METHODS AND UTILITIES
 *****************************************************************************/

/**
 * @brief Init method after creating a new leaf page
 *
 * After creating a new leaf page from buffer pool, must call initialize method to set default values,
 * including set page type, set current size to zero, set page id/parent id, set
 * next page id and set max size.
 *
 * @param max_size Max size of the leaf node
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::Init(int max_size) { SetMaxSize(max_size); }

/**
 * @brief Helper function for fetching tombstones of a page.
 * @return The last `NumTombs` keys with pending deletes in this page in order of recency (oldest at front).
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::GetTombstones() const -> std::vector<KeyType> {
  auto vec = std::vector<KeyType>{};
  vec.reserve(GetSize());
  for (auto e : tombstones_) {
    vec.emplace_back(key_array_[e]);
  }
  return vec;
}

/**
 * Helper methods to set/get next page id
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::GetNextPageId() const -> page_id_t { return next_page_id_; }

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::SetNextPageId(page_id_t next_page_id) { next_page_id_ = next_page_id; }

/*
 * Helper method to find and return the key associated with input "index" (a.k.a
 * array offset)
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::KeyAt(int index) const -> KeyType { return key_array_[index]; }

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::LowerBoundKeyIndex(const KeyType &key, KeyComparator &comparator) const -> int {
  auto first = key_array_;
  auto last = key_array_ + GetSize();

  auto it = std::lower_bound(first, last, key, comparator);
  return static_cast<int>(std::distance(first, it));
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::ValueAt(int index) const -> ValueType { return rid_array_[index]; }

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::Split(WritePageGuard &guard) -> KeyType {
  BUSTUB_ASSERT(GetSize() == GetMaxSize(), "Only can split a full page node");

  auto middle_idx = GetSize() / 2;
  auto key = KeyAt(middle_idx);

  auto left_count = GetSize() / 2;
  auto right_key_start_idx = GetSize() / 2 + 1;

  auto new_page = guard.AsMut<B_PLUS_TREE_LEAF_PAGE_TYPE>();
  SetNextPageId(guard.GetPageId());

  std::copy(key_array_ + right_key_start_idx, key_array_ + GetSize(), new_page->key_array_);
  std::copy(rid_array_ + right_key_start_idx, rid_array_ + GetSize(), new_page->rid_array_);

  SetSize(left_count);
  new_page->SetSize(GetSize() - left_count);
  return key;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::Insert(const KeyType &key, const ValueType &value, KeyComparator &comparator) -> bool {
  BUSTUB_ASSERT(GetSize() < GetMaxSize(), "The page should not be full");

  auto idx = LowerBoundKeyIndex(key, comparator);
  if (idx < GetMaxSize() && rid_array_[idx] == value) return false;

  if (idx < GetMaxSize()) {
    std::move_backward(key_array_ + idx, key_array_ + GetSize(), key_array_ + GetSize() + 1);
    std::move_backward(rid_array_ + idx, rid_array_ + GetSize(), rid_array_ + GetSize() + 1);
  }
  key_array_[idx] = key;
  rid_array_[idx] = value;
  SetSize(GetSize() + 1);
  return true;
}

template class BPlusTreeLeafPage<GenericKey<4>, RID, GenericComparator<4>>;

template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, 3>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, 2>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, 1>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, -1>;

template class BPlusTreeLeafPage<GenericKey<16>, RID, GenericComparator<16>>;

template class BPlusTreeLeafPage<GenericKey<32>, RID, GenericComparator<32>>;

template class BPlusTreeLeafPage<GenericKey<64>, RID, GenericComparator<64>>;
}  // namespace bustub
