// Copyright 2024 The Lynx Authors. All rights reserved.
// Licensed under the Apache License Version 2.0 that can be found in the
// LICENSE file in the root directory of this source tree.

#include "clay/ui/compositing/pending_external_view_layer.h"

#include "build/build_config.h"

namespace clay {
namespace {

bool ShouldUseExternalRootForOverlay(bool is_overlay) {
#if defined(OS_ANDROID) || defined(OS_IOS) || defined(OS_HARMONY)
  return is_overlay;
#else
  return false;
#endif
}

}  // namespace

PendingExternalViewLayer::PendingExternalViewLayer(const ElementId &element_id,
                                                   const skity::Vec2 &size,
                                                   bool is_overlay)
    : element_id_(element_id),
      size_(size),
      is_external_root_(ShouldUseExternalRootForOverlay(is_overlay)) {}
void PendingExternalViewLayer::AddToFrame(FrameBuilder *builder,
                                          const FloatPoint &offset) {
  builder->PushExternalViewLayer(element_id_, size_, is_external_root_);
  AddChildrenToFrame(builder, is_external_root_ ? FloatPoint() : offset);
  builder->Pop();
}

}  // namespace clay
