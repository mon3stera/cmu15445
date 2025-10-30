//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree_internal_page.cpp
//
// Identification: src/storage/page/b_plus_tree_internal_page.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include <iostream>
#include <sstream>

#include "common/exception.h"
#include "storage/page/b_plus_tree_internal_page.h"

namespace bustub {
/*****************************************************************************
 * HELPER METHODS AND UTILITIES
 *****************************************************************************/

/**
 * @brief Init method after creating a new internal page.
 *
 * Writes the necessary header information to a newly created page,
 * including set page type, set current size, set page id, set parent id and set max page size,
 * must be called after the creation of a new page to make a valid BPlusTreeInternalPage.
 *
 * @param max_size Maximal size of the page
 */
INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::Init(int max_size) { SetMaxSize(max_size); }

/**
 * @brief Helper method to get/set the key associated with input "index"(a.k.a
 * array offset).
 *
 * @param index The index of the key to get. Index must be non-zero.
 * @return Key at index
 */
INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::KeyAt(int index) const -> KeyType { return key_array_[index]; }

/**
 * @brief Set key at the specified index.
 *
 * @param index The index of the key to set. Index must be non-zero.
 * @param key The new value for key
 */
INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::SetKeyAt(int index, const KeyType &key) { key_array_[index] = key; }

INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::SetValueAt(int index, const ValueType &value) { page_id_array_[index] = value; }

/**
 * @brief Helper method to get the value associated with input "index"(a.k.a array
 * offset)
 *
 * @param index The index of the value to get.
 * @return Value at index
 */
INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::ValueAt(int index) const -> ValueType { return page_id_array_[index]; }

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::ValueIndex(const ValueType &value) const -> int {
  for (int i = 0; i < GetSize(); i++) {
    if (value == page_id_array_[i]) return i;
  }
  return -1;
}

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::LowerBoundKeyIndex(const KeyType &key, KeyComparator &comparator) const -> int {
  if (GetSize() <= 1) return 1;

  auto first = key_array_ + 1;
  auto last = key_array_ + GetSize();

  auto it = std::lower_bound(first, last, key, comparator);
  return static_cast<int>(std::distance(first, it));
}

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::LeftPageId(int index) const -> page_id_t {
  BUSTUB_ASSERT(index >= 1, "For internal page, the key index must not less than 1");
  return page_id_array_[index - 1];
}

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::RightPageId(int index) const -> page_id_t {
  BUSTUB_ASSERT(index >= 1 && index <= GetSize() - 1, "For internal page, the key index must be in [1, GetSize() - 1]");
  return page_id_array_[index];
}

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::Split(WritePageGuard &guard) -> KeyType {
  BUSTUB_ASSERT(GetSize() == GetMaxSize(), "Only can split a full page node");

  auto middle_idx = GetSize() / 2;
  auto key = KeyAt(middle_idx);

  auto left_key_count = GetSize() / 2 - 1;
  auto right_key_start_idx = GetSize() / 2 + 1;

  auto new_page = guard.AsMut<B_PLUS_TREE_INTERNAL_PAGE_TYPE>();

  std::copy(key_array_ + right_key_start_idx, key_array_ + GetSize(), new_page->key_array_ + 1);
  std::copy(page_id_array_ + right_key_start_idx - 1, page_id_array_ + GetSize(), new_page->page_id_array_);

  SetSize(left_key_count + 1);
  new_page->SetSize(GetSize() - left_key_count - 1);
  return key;
}

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::Insert(KeyType &key, const ValueType &value, KeyComparator &comparator) -> bool {
  BUSTUB_ASSERT(GetSize() < GetMaxSize(), "The node should not be full");

  auto cur_size = GetSize();
  auto cur_max_size = GetMaxSize();

  auto idx = LowerBoundKeyIndex(key, comparator);
  if (idx < cur_max_size && !comparator(key_array_[idx], key)) return false;

  std::move_backward(key_array_ + idx, key_array_ + cur_size, key_array_ + cur_size + 1);
  std::move_backward(page_id_array_ + idx, page_id_array_ + cur_size, page_id_array_ + cur_size + 1);
  key_array_[idx] = key;
  page_id_array_[idx] = value;
  SetSize(cur_size + 1);
  return true;
}

// valuetype for internalNode should be page id_t
template class BPlusTreeInternalPage<GenericKey<4>, page_id_t, GenericComparator<4>>;
template class BPlusTreeInternalPage<GenericKey<8>, page_id_t, GenericComparator<8>>;
template class BPlusTreeInternalPage<GenericKey<16>, page_id_t, GenericComparator<16>>;
template class BPlusTreeInternalPage<GenericKey<32>, page_id_t, GenericComparator<32>>;
template class BPlusTreeInternalPage<GenericKey<64>, page_id_t, GenericComparator<64>>;
}  // namespace bustub
