// :bustub-keep-private:
//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// arc_replacer.cpp
//
// Identification: src/buffer/arc_replacer.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "buffer/arc_replacer.h"
#include <optional>
#include "common/config.h"

namespace bustub {

/**
 *
 * TODO(P1): Add implementation
 *
 * @brief a new ArcReplacer, with lists initialized to be empty and target size to 0
 * @param num_frames the maximum number of frames the ArcReplacer will be required to cache
 */
ArcReplacer::ArcReplacer(size_t num_frames) : replacer_size_(num_frames) {}

/**
 * TODO(P1): Add implementation
 *
 * @brief Performs the Replace operation as described by the writeup
 * that evicts from either mfu_ or mru_ into its corresponding ghost list
 * according to balancing policy.
 *
 * If you wish to refer to the original ARC paper, please note that there are
 * two changes in our implementation:
 * 1. When the size of mru_ equals the target size, we don't check
 * the last access as the paper did when deciding which list to evict from.
 * This is fine since the original decision is stated to be arbitrary.
 * 2. Entries that are not evictable are skipped. If all entries from the desired side
 * (mru_ / mfu_) are pinned, we instead try victimize the other side (mfu_ / mru_),
 * and move it to its corresponding ghost list (mfu_ghost_ / mru_ghost_).
 *
 * @return frame id of the evicted frame, or std::nullopt if cannot evict
 */
auto ArcReplacer::Evict() -> std::optional<frame_id_t> {
  auto _guard = std::lock_guard{latch_};

  if (!curr_size_) {
    return std::nullopt;
  }

  auto first = std::ref(mru_);
  auto first_ghost = std::ref(mru_ghost_);
  auto second = std::ref(mfu_);
  auto second_ghost = std::ref(mfu_ghost_);
  auto first_ghost_status = ArcStatus::MRU_GHOST;
  auto second_ghost_status = ArcStatus::MFU_GHOST;

  if (mru_.size() < mru_target_size_) {
    std::swap(first, second);
    std::swap(first_ghost, second_ghost);
    std::swap(first_ghost_status, second_ghost_status);
  }

  return or_else([&] { return TryEvict(first, first_ghost, first_ghost_status); },
                 [&] { return TryEvict(second, second_ghost, second_ghost_status); });
}

/**
 * TODO(P1): Add implementation
 *
 * @brief Record access to a frame, adjusting ARC bookkeeping accordingly
 * by bring the accessed page to the front of mfu_ if it exists in any of the lists
 * or the front of mru_ if it does not.
 *
 * Performs the operations EXCEPT REPLACE described in original paper, which is
 * handled by `Evict()`.
 *
 * Consider the following four cases, handle accordingly:
 * 1. Access hits mru_ or mfu_
 * 2/3. Access hits mru_ghost_ / mfu_ghost_
 * 4. Access misses all the lists
 *
 * This routine performs all changes to the four lists as preperation
 * for `Evict()` to simply find and evict a victim into ghost lists.
 *
 * Note that frame_id is used as identifier for alive pages and
 * page_id is used as identifier for the ghost pages, since page_id is
 * the unique identifier to the page after it's dead.
 * Using page_id for alive pages should be the same since it's one to one mapping,
 * but using frame_id is slightly more intuitive.
 *
 * @param frame_id id of frame that received a new access.
 * @param page_id id of page that is mapped to the frame.
 * @param access_type type of access that was received. This parameter is only needed for
 * leaderboard tests.
 */
void ArcReplacer::RecordAccess(frame_id_t frame_id, page_id_t page_id, [[maybe_unused]] AccessType access_type) {
  auto _guard = std::lock_guard{latch_};

  if (const auto it = alive_map_.find(frame_id); it != alive_map_.end()) {
    // Move the page to the front of MFU.
    if (auto &status = it->second->arc_status_; status == ArcStatus::MRU) {
      mru_.remove(frame_id);
      mfu_.push_front(frame_id);
      status = ArcStatus::MFU;
    }
    return;
  }

  if (auto it = ghost_map_.find(page_id); it != ghost_map_.end()) {
    auto status = it->second->arc_status_;

    auto mru_ghost_size = mru_ghost_.size();
    auto mfu_ghost_size = mfu_ghost_.size();

    int offset = mru_ghost_size >= mfu_ghost_size ? 1 : mfu_ghost_size / mru_ghost_size;
    auto &src_ghost = mru_ghost_;

    if (status == ArcStatus::MFU_GHOST) {
      offset = mfu_ghost_size >= mru_ghost_size ? -1 : mru_ghost_size / mfu_ghost_size;
      src_ghost = mfu_ghost_;
    }

    mru_target_size_ =
        static_cast<int>(std::clamp(static_cast<int>(mru_target_size_) + offset, 0, static_cast<int>(replacer_size_)));

    src_ghost.remove(page_id);
    ghost_map_.erase(page_id);
    PushFrontTo(mfu_, std::make_shared<FrameStatus>(page_id, frame_id, false, ArcStatus::MFU));
    return;
  }

  auto src_ghost = std::optional<std::reference_wrapper<FastList<page_id_t>>>();
  if (mru_.size() + mru_ghost_.size() == replacer_size_)
    src_ghost = {mru_ghost_};
  else if (mru_.size() + mfu_.size() + mru_ghost_.size() + mfu_ghost_.size() == 2 * replacer_size_)
    src_ghost = {mfu_ghost_};

  if (src_ghost.has_value()) {
    auto &list = src_ghost.value().get();
    PopBackFromGhostUnchecked(list);
  }

  PushFrontTo(mru_, std::make_shared<FrameStatus>(page_id, frame_id, false, ArcStatus::MRU));
}

/**
 * TODO(P1): Add implementation
 *
 * @brief Toggle whether a frame is evictable or non-evictable. This function also
 * controls replacer's size. Note that size is equal to number of evictable entries.
 *
 * If a frame was previously evictable and is to be set to non-evictable, then size should
 * decrement. If a frame was previously non-evictable and is to be set to evictable,
 * then size should increment.
 *
 * If frame id is invalid, throw an exception or abort the process.
 *
 * For other scenarios, this function should terminate without modifying anything.
 *
 * @param frame_id id of frame whose 'evictable' status will be modified
 * @param set_evictable whether the given frame is evictable or not
 */
void ArcReplacer::SetEvictable(frame_id_t frame_id, bool set_evictable) {
  auto _guard = std::lock_guard{latch_};

  if (set_evictable && !alive_map_[frame_id]->evictable_) ++curr_size_;
  if (!set_evictable && alive_map_[frame_id]->evictable_) --curr_size_;
  alive_map_[frame_id]->evictable_ = set_evictable;
}

/**
 * TODO(P1): Add implementation
 *
 * @brief Remove an evictable frame from replacer.
 * This function should also decrement replacer's size if removal is successful.
 *
 * Note that this is different from evicting a frame, which always remove the frame
 * decided by the ARC algorithm.
 *
 * If Remove is called on a non-evictable frame, throw an exception or abort the
 * process.
 *
 * If specified frame is not found, directly return from this function.
 *
 * @param frame_id id of frame to be removed
 */
void ArcReplacer::Remove(frame_id_t frame_id) {
  auto _guard = std::lock_guard{latch_};

  if (!alive_map_.count(frame_id)) return;
  alive_map_.erase(frame_id);
  mru_.remove(frame_id);
  mfu_.remove(frame_id);
  --curr_size_;
}

/**
 * TODO(P1): Add implementation
 *
 * @brief Return replacer's size, which tracks the number of evictable frames.
 *
 * @return size_t
 */
auto ArcReplacer::Size() -> size_t { return curr_size_; }

}  // namespace bustub
