//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree.cpp
//
// Identification: src/storage/index/b_plus_tree.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "storage/index/b_plus_tree.h"
#include "buffer/traced_buffer_pool_manager.h"
#include "storage/index/b_plus_tree_debug.h"

namespace bustub {

FULL_INDEX_TEMPLATE_ARGUMENTS
BPLUSTREE_TYPE::BPlusTree(std::string name, page_id_t header_page_id, BufferPoolManager *buffer_pool_manager,
                          const KeyComparator &comparator, int leaf_max_size, int internal_max_size)
    : bpm_(std::make_shared<TracedBufferPoolManager>(buffer_pool_manager)),
      index_name_(std::move(name)),
      comparator_(std::move(comparator)),
      leaf_max_size_(leaf_max_size),
      internal_max_size_(internal_max_size),
      header_page_id_(header_page_id) {
  WritePageGuard guard = bpm_->WritePage(header_page_id_);
  auto root_page = guard.AsMut<BPlusTreeHeaderPage>();
  root_page->root_page_id_ = INVALID_PAGE_ID;
}

/**
 * @brief Helper function to decide whether current b+tree is empty
 * @return Returns true if this B+ tree has no keys and values.
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::IsEmpty() const -> bool {
  auto guard = bpm_->ReadPage(header_page_id_);
  auto root_page = guard.As<BPlusTreeHeaderPage>();
  return root_page->root_page_id_ != INVALID_PAGE_ID;
}

/*****************************************************************************
 * SEARCH
 *****************************************************************************/
/**
 * @brief Return the only value that associated with input key
 *
 * This method is used for point query
 *
 * @param key input key
 * @param[out] result vector that stores the only value that associated with input key, if the value exists
 * @return : true means key exists
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::GetValue(const KeyType &key, std::vector<ValueType> *result) -> bool {
  // Declaration of context instance. Using the Context is not necessary but advised.
  Context ctx;

  auto cur_page_guard_opt = TryReadRootPage();
  if (!cur_page_guard_opt.has_value()) return false;

  auto cur_page_guard = std::move(cur_page_guard_opt.value());
  auto cur_page = cur_page_guard.template As<BPlusTreePage>();

  while (true) {
    if (cur_page->IsLeafPage()) {
      auto leaf_page = cur_page_guard.template As<LeafPage>();
      auto key_index = leaf_page->LowerBoundKeyIndex(key, comparator_);

      if (key_index < leaf_page->GetSize()) {
        result->emplace_back(leaf_page->ValueAt(key_index));
        return true;
      }
      return false;
    }

    auto internal_page = cur_page_guard.template As<InternalPage>();
    auto key_index = internal_page->LowerBoundKeyIndex(key, comparator_);

    BUSTUB_ASSERT(key_index >= 1, "The key index must not less than 1");

    auto next_page_id = internal_page->LeftPageId(key_index);

    // Latch Crabbing: drop the parent latch.
    cur_page_guard.Drop();
    cur_page_guard = bpm_->ReadPage(next_page_id);
    cur_page = cur_page_guard.template As<BPlusTreePage>();
  }
}

/*****************************************************************************
 * INSERTION
 *****************************************************************************/
/**
 * @brief Insert constant key & value pair into b+ tree
 *
 * if current tree is empty, start new tree, update root page id and insert
 * entry; otherwise, insert into leaf page.
 *
 * @param key the key to insert
 * @param value the value associated with key
 * @return: since we only support unique key, if user try to insert duplicate
 * keys return false; otherwise, return true.
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::Insert(const KeyType &key, const ValueType &value) -> bool {
  // Declaration of context instance. Using the Context is not necessary but advised.
  auto cur_page_guard_opt = TryWriteRootPage();
  if (!cur_page_guard_opt.has_value()) {
    NewRootPage(key, value);
    return true;
  }

  auto cur_page_guard = std::move(cur_page_guard_opt.value());
  auto cur_page = cur_page_guard.template As<BPlusTreePage>();

  // The root node is full, so we must split it and increase tree height by one.
  if (cur_page->IsFull()) {
    auto root_page_id = SplitRoot(cur_page_guard);
    cur_page_guard = bpm_->WritePage(root_page_id);
    cur_page = cur_page_guard.template As<BPlusTreePage>();
  }

  while (true) {
    // If the current page is leaf page, it must have capacity to insert a new key-pair.
    if (cur_page->IsLeafPage()) {
      auto leaf_page = cur_page_guard.template AsMut<LeafPage>();
      return leaf_page->Insert(key, value, comparator_);
    }

    auto internal_page = cur_page_guard.template AsMut<InternalPage>();
    auto key_index = internal_page->LowerBoundKeyIndex(key, comparator_);

    BUSTUB_ASSERT(key_index >= 1, "The key index must not be less than 1");

    auto next_page_id = internal_page->LeftPageId(key_index);
    auto next_page_guard = bpm_->WritePage(next_page_id);
    auto next_page = next_page_guard.template As<BPlusTreePage>();

    auto split_page_id = -1;
    if (next_page->IsFull() && next_page->IsLeafPage()) split_page_id = SplitLeaf(cur_page_guard, next_page_guard);
    if (next_page->IsFull() && !next_page->IsLeafPage()) split_page_id = SplitInternal(cur_page_guard, next_page_guard);

    // If the next page has been split, we should go to the newly split node.
    next_page_id = split_page_id != -1 ? split_page_id : next_page_id;

    // Latch Crabbing: drop the parent latch.
    // Important: if there is no split occurred, we will try getting another WritePageGuard of the same next_page_id,
    // which will cause a deadlock!
    next_page_guard.Drop();
    cur_page_guard = bpm_->WritePage(next_page_id);
    cur_page = cur_page_guard.template As<BPlusTreePage>();
  }
}

/*****************************************************************************
 * REMOVE
 *****************************************************************************/
/**
 * @brief Delete key & value pair associated with input key
 * If current tree is empty, return immediately.
 * If not, User needs to first find the right leaf page as deletion target, then
 * delete entry from leaf page. Remember to deal with redistribute or merge if
 * necessary.
 *
 * @param key input key
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
void BPLUSTREE_TYPE::Remove(const KeyType &key) {
  // Declaration of context instance.
  Context ctx;
  UNIMPLEMENTED("TODO(P2): Add implementation.");
}

/*****************************************************************************
 * INDEX ITERATOR
 *****************************************************************************/
/**
 * @brief Input parameter is void, find the leftmost leaf page first, then construct
 * index iterator
 *
 * You may want to implement this while implementing Task #3.
 *
 * @return : index iterator
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::Begin() -> INDEXITERATOR_TYPE { UNIMPLEMENTED("TODO(P2): Add implementation."); }

/**
 * @brief Input parameter is low key, find the leaf page that contains the input key
 * first, then construct index iterator
 * @return : index iterator
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::Begin(const KeyType &key) -> INDEXITERATOR_TYPE { UNIMPLEMENTED("TODO(P2): Add implementation."); }

/**
 * @brief Input parameter is void, construct an index iterator representing the end
 * of the key/value pair in the leaf node
 * @return : index iterator
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::End() -> INDEXITERATOR_TYPE { UNIMPLEMENTED("TODO(P2): Add implementation."); }

/**
 * @return Page id of the root of this tree
 *
 * You may want to implement this while implementing Task #3.
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::GetRootPageId() -> page_id_t {
  return TryGetRootPageId().value();
}

template class BPlusTree<GenericKey<4>, RID, GenericComparator<4>>;

template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, 3>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, 2>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, 1>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, -1>;

template class BPlusTree<GenericKey<16>, RID, GenericComparator<16>>;

template class BPlusTree<GenericKey<32>, RID, GenericComparator<32>>;

template class BPlusTree<GenericKey<64>, RID, GenericComparator<64>>;

}  // namespace bustub
