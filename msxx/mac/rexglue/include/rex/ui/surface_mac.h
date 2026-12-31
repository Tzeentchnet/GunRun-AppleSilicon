// SPDX-License-Identifier: GPL-3.0-only
// The Metal layer of an SDL window, which MoltenVK draws into
#pragma once
#include <rex/ui/surface.h>

struct SDL_Window;

namespace rex::ui {

class MetalLayerSurface final : public Surface {
 public:
  MetalLayerSurface(SDL_Window* window, void* layer) : window_(window), layer_(layer) {}
  TypeIndex GetType() const override { return kTypeIndex_MetalLayer; }
  void* layer() const { return layer_; }  // (a CAMetalLayer*)

 protected:
  bool GetSizeImpl(uint32_t& width_out, uint32_t& height_out) const override;  // (window_sdl.cpp)

 private:
  SDL_Window* window_;
  void* layer_;
};

}  // namespace rex::ui
