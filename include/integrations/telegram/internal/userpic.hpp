#pragma once

#include <rgf/render/qt/internal/paint_api.hpp>

namespace integrations::telegram::internal {

struct PeerData;
struct PeerUserpicView;
struct PaintUserpicContext;

// Telegram Desktop 7.5.1, MSVC x64: the 16-byte by-value context is
// passed indirectly in R9. Preserve the caller's temporary when forwarding
// across the compiler ABI boundary rather than copying it as a GCC aggregate.
using PaintPeerUserpicFn = void (*)(const PeerData* peer,
                                    rgf::render::qt::internal::Painter& painter,
                                    PeerUserpicView& view,
                                    PaintUserpicContext& context);

}  // namespace integrations::telegram::internal
