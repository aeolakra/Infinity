#pragma once

#include "state/infinity_store.hpp"
#include <pixelzero/base.hpp>

namespace infinity {
pixelzero::Widget build_receive_screen(InfinityStore& store);
pixelzero::Widget build_incoming_offer_overlay(InfinityStore& store);
}
