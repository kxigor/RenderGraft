#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <rgf/render/qt/paint_api.hpp>
#include <type_traits>

namespace rgf::render::qt::internal {

struct WidgetHashNode {
  std::uintptr_t windowId;
  Widget* widget;
};

inline constexpr std::size_t kWidgetHashSpanBucketCount{128};
inline constexpr std::uint8_t kWidgetHashUnusedEntry{0xff};

// QHashPrivate::Span<Node> stores live bucket-to-entry indices separately.
// Unused allocated entries contain free-list storage, not live widgets.
struct WidgetHashSpan {
  std::array<std::uint8_t, kWidgetHashSpanBucketCount> offsets;
  WidgetHashNode* entries;
  std::uint8_t allocated;
  std::uint8_t nextFree;
};

struct WidgetHashData {
  std::int32_t referenceCount;
  std::size_t size;
  std::size_t numBuckets;
  std::size_t seed;
  WidgetHashSpan* spans;
};

}  // namespace rgf::render::qt::internal

namespace rgf::render::qt {

struct WidgetMapper {
  internal::WidgetHashData* data;
};

}  // namespace rgf::render::qt

namespace rgf::render::qt::internal {

inline constexpr std::size_t kWidgetHashDataSize{40};
inline constexpr std::size_t kWidgetHashSizeOffset{8};
inline constexpr std::size_t kWidgetHashBucketCountOffset{16};
inline constexpr std::size_t kWidgetHashSeedOffset{24};
inline constexpr std::size_t kWidgetHashSpansOffset{32};
inline constexpr std::size_t kWidgetHashSpanSize{144};
inline constexpr std::size_t kWidgetHashEntriesOffset{128};
inline constexpr std::size_t kWidgetHashAllocatedOffset{136};
inline constexpr std::size_t kWidgetHashNextFreeOffset{137};
inline constexpr std::size_t kWidgetHashNodeSize{16};
inline constexpr std::size_t kWidgetHashWidgetOffset{8};

static_assert(std::is_standard_layout_v<WidgetHashNode>);
static_assert(std::is_standard_layout_v<WidgetHashSpan>);
static_assert(std::is_standard_layout_v<WidgetHashData>);
static_assert(std::is_standard_layout_v<WidgetMapper>);

static_assert(offsetof(WidgetMapper, data) == 0);
static_assert(offsetof(WidgetHashNode, windowId) == 0);
static_assert(offsetof(WidgetHashSpan, offsets) == 0);
static_assert(offsetof(WidgetHashData, referenceCount) == 0);
static_assert(sizeof(void*) != kHostPointerSize ||
              sizeof(WidgetHashData) == kWidgetHashDataSize);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashData, size) == kWidgetHashSizeOffset);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashData, numBuckets) ==
                  kWidgetHashBucketCountOffset);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashData, seed) == kWidgetHashSeedOffset);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashData, spans) == kWidgetHashSpansOffset);
static_assert(sizeof(void*) != kHostPointerSize ||
              sizeof(WidgetHashSpan) == kWidgetHashSpanSize);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashSpan, entries) == kWidgetHashEntriesOffset);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashSpan, allocated) ==
                  kWidgetHashAllocatedOffset);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashSpan, nextFree) == kWidgetHashNextFreeOffset);
static_assert(sizeof(void*) != kHostPointerSize ||
              sizeof(WidgetHashNode) == kWidgetHashNodeSize);
static_assert(sizeof(void*) != kHostPointerSize ||
              offsetof(WidgetHashNode, widget) == kWidgetHashWidgetOffset);

}  // namespace rgf::render::qt::internal
