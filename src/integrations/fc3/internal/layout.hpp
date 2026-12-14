#pragma once

// Where things sit in the game's memory, split by the subject each source file
// works on. Everything here is a fact about the binary; what counts as a
// plausible value read from it lives in limits.hpp, and the byte patterns the
// weapon patches match on live in signatures.hpp.

#include "layout/agent.hpp"
#include "layout/bones.hpp"
#include "layout/camera.hpp"
#include "layout/collision.hpp"
#include "layout/entity.hpp"
#include "layout/module.hpp"
#include "layout/scheduler.hpp"
