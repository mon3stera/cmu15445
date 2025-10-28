
//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// arc_replacer.h
//
// Identification: src/include/buffer/arc_replacer.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#pragma once

#include <algorithm>
#include <deque>
#include <list>
#include <memory>
#include <mutex>  // NOLINT
#include <optional>
#include <unordered_map>

#include "common/config.h"
#include "common/macros.h"

template <class T>
class FastList {
private:
  std::list<T> elements;
  std::unordered_map<T, typename std::list<T>::iterator> index;

public:
  void push_back(const T& value) {
    elements.push_back(value);
    index[value] = std::prev(elements.end());
  }

  void push_front(const T& value) {
    elements.push_front(value);
    index[value] = elements.begin();
  }

  auto pop_back() -> T {
    auto back = elements.back();
    elements.pop_back();
    index.erase(back);
    return back;
  }

  auto pop_front() -> T {
    auto front = elements.front();
    elements.pop_front();
    index.erase(front);
    return front;
  }

  auto remove(const T& value) {
    if (auto it = index.find(value); it != index.end()) {
      elements.erase(it->second);
      index.erase(value);
    }
  }

  auto rbegin() {
    return elements.rbegin();
  }

  auto rend() {
    return elements.rend();
  }

  auto size() -> size_t {
    return elements.size();
  }

  void erase(typename std::list<T>::iterator it) {
    elements.erase(it);
  }
};

namespace bustub {

enum class AccessType { Unknown = 0, Lookup, Scan, Index };

enum class ArcStatus { MRU, MFU, MRU_GHOST, MFU_GHOST };

// TODO(student): You can modify or remove this struct as you like.
struct FrameStatus {
  page_id_t page_id_;
  frame_id_t frame_id_;
  bool evictable_;
  ArcStatus arc_status_;
  FrameStatus(page_id_t pid, frame_id_t fid, bool ev, ArcStatus st)
      : page_id_(pid), frame_id_(fid), evictable_(ev), arc_status_(st) {}
};

/**
 * ArcReplacer implements the ARC replacement policy.
 */
class ArcReplacer {
 public:
  explicit ArcReplacer(size_t num_frames);

  DISALLOW_COPY_AND_MOVE(ArcReplacer);

  /**
   * TODO(P1): Add implementation
   *
   * @brief Destroys the LRUReplacer.
   */
  ~ArcReplacer() = default;

  auto Evict() -> std::optional<frame_id_t>;
  void RecordAccess(frame_id_t frame_id, page_id_t page_id, AccessType access_type = AccessType::Unknown);
  void SetEvictable(frame_id_t frame_id, bool set_evictable);
  void Remove(frame_id_t frame_id);
  auto Size() -> size_t;

 private:
  // TODO(student): implement me! You can replace or remove these member variables as you like.
  FastList<frame_id_t> mru_;
  FastList<frame_id_t> mfu_;
  FastList<page_id_t> mru_ghost_;
  FastList<page_id_t> mfu_ghost_;

  /* record entries in mru_ and mfu_
   * this uses frame_id_t to guarantee no duplicate records for the same
   * frame when they are alive */
  std::unordered_map<frame_id_t, std::shared_ptr<FrameStatus>> alive_map_;
  /* record entries in mru_ghost_ and mfu_ghost_
   * this uses page_id_t but not frame_id_t because page_id is the unique
   * identifier in ghost lists */
  std::unordered_map<page_id_t, std::shared_ptr<FrameStatus>> ghost_map_;

  /* alive, evictable entries count */
  [[maybe_unused]] size_t curr_size_{0};
  /* p as in original paper */
  [[maybe_unused]] size_t mru_target_size_{0};
  /* c as in original paper */
  [[maybe_unused]] size_t replacer_size_;

  std::mutex latch_;

  // TODO(student): You can add member variables / functions as you like.
  auto TryEvict(FastList<frame_id_t>& src, FastList<page_id_t>& dst, ArcStatus status) -> std::optional<frame_id_t> {
    auto it = std::find_if(src.rbegin(), src.rend(), [&](frame_id_t cur) {
      return alive_map_[cur]->evictable_;
    });

    if (it == src.rend()) {
      return std::nullopt;
    }

    auto frame_id = *it;
    auto page_id = alive_map_[frame_id]->page_id_;

    dst.push_front(page_id);
    ghost_map_[page_id] = std::make_shared<FrameStatus>(page_id, frame_id, false, status);

    --curr_size_;
    src.erase(std::prev(it.base()));
    alive_map_.erase(frame_id);
    return {frame_id};
  }

  auto PopBackFromGhostUnchecked(FastList<page_id_t>& src) -> page_id_t {
    auto res = src.pop_back();
    ghost_map_.erase(res);
    return res;
  }

  auto PushFrontTo(FastList<frame_id_t>& dst, std::shared_ptr<FrameStatus> status) {
    dst.push_front(status->frame_id_);
    alive_map_[status->frame_id_] = status;
  }
};

}  // namespace bustub

template <typename F1, typename F2>
auto or_else(F1&& first_try, F2&& second_try) {
  if (auto result = first_try(); result) {
    return result;
  }
  return second_try();
}

