// Copyright 2024 The Lynx Authors. All rights reserved.
// Licensed under the Apache License Version 2.0 that can be found in the
// LICENSE file in the root directory of this source tree.

#include "clay/flow/layers/external_view_layer.h"

#include <memory>
#include <utility>

#include "build/build_config.h"
#include "clay/flow/embedded_views.h"
#include "clay/fml/logging.h"

namespace clay {
namespace {

bool ShouldUseExternalRootForOverlay(bool is_overlay) {
#if defined(OS_ANDROID) || defined(OS_IOS) || defined(OS_HARMONY)
  return is_overlay;
#else
  return false;
#endif
}

PrerollContext MakeExternalRootPrerollContext(PrerollContext* context,
                                              LayerStateStack& state_stack) {
  return {
      context->raster_cache,
      context->gr_context,
      context->compositor_state,
      state_stack,
#ifndef ENABLE_SKITY
      context->dst_color_space,
#endif
      context->surface_needs_readback,
      context->raster_time,
      context->ui_time,
      context->drawable_image_registry,
      context->frame_device_pixel_ratio,
      false,
      false,
      false,
      false,
      false,
      false,
      false,
      false,
      0,
      context->raster_cached_entries,
      context->request_new_frame,
  };
}

PaintContext MakeExternalRootPaintContext(PaintContext& context,
                                          LayerStateStack& state_stack,
                                          clay::GrCanvas* canvas) {
  return {
    state_stack, canvas, context.gr_context,
#ifndef ENABLE_SKITY
        context.dst_color_space,
#endif
        context.compositor_state, context.raster_time, context.ui_time,
        context.drawable_image_registry, context.raster_cache,
        context.frame_device_pixel_ratio, context.layer_snapshot_store,
        context.enable_leaf_layer_tracing, context.only_draw_punch_hole,
#if !defined(NDEBUG)
        context.enable_debug_borders, context.enable_raster_cache_tag,
#endif
  };
}

void MergeExternalRootPrerollFlags(PrerollContext* context,
                                   const PrerollContext& root_context) {
  context->surface_needs_readback |= root_context.surface_needs_readback;
  context->has_drawable_image_layer |= root_context.has_drawable_image_layer;
  context->has_punch_hole_layer |= root_context.has_punch_hole_layer;
  context->has_deferred_image |= root_context.has_deferred_image;
  context->has_running_picture_animation |=
      root_context.has_running_picture_animation;
  context->has_running_transform_animation |=
      root_context.has_running_transform_animation;
  context->renderable_state_flags |= root_context.renderable_state_flags;
}

}  // namespace

ExternalViewLayer::ExternalViewLayer(const clay::ElementId& element_id,
                                     const skity::Vec2& size, bool is_overlay)
    : element_id_(element_id),
      size_(size),
      is_external_root_(ShouldUseExternalRootForOverlay(is_overlay)) {}
void ExternalViewLayer::Preroll(PrerollContext* context) {
  if (context->compositor_state == nullptr) {
    FML_DLOG(ERROR) << "Trying to embed a platform view but the PrerollContext "
                       "does not support embedding";
    return;
  }
  if (is_external_root_) {
    LayerStateStack root_state_stack;
    root_state_stack.set_preroll_delegate(kGiantRect, skity::Matrix());
    PrerollContext root_context =
        MakeExternalRootPrerollContext(context, root_state_stack);
    ContainerLayer::Preroll(&root_context);
    root_state_stack.clear_delegate();
    MergeExternalRootPrerollFlags(context, root_context);
  } else {
    ContainerLayer::Preroll(context);
  }
  context->has_platform_view = true;
  context->paints_into_platform_view_slice = true;
  set_subtree_has_platform_view(true);
  MutatorsStack mutators;
  skity::Matrix matrix = skity::Matrix();
  if (!is_external_root_) {
    context->state_stack.fill(&mutators);
    matrix = context->state_stack.transform_4x4();
  }
  std::unique_ptr<EmbeddedViewParams> params =
      std::make_unique<EmbeddedViewParams>(
          matrix, size_, mutators, EmbeddedViewPresentationKind::kOverlayLayer,
          is_external_root_);
  context->compositor_state->PrerollCompositeEmbeddedView(element_id_.view_id(),
                                                          std::move(params));
}

void ExternalViewLayer::Paint(clay::PaintContext& context) const {
  FML_DCHECK(needs_painting(context));
  if (!context.compositor_state) {
    return;
  }
  auto previous_canvas = context.canvas;
  clay::GrCanvas* canvas =
      context.compositor_state->CompositeEmbeddedView(element_id_.view_id());
  FML_DCHECK(canvas != nullptr);
  if (is_external_root_) {
    LayerStateStack root_state_stack;
    root_state_stack.set_delegate(canvas);
    PaintContext root_context =
        MakeExternalRootPaintContext(context, root_state_stack, canvas);
    PaintChildren(root_context);
    root_state_stack.clear_delegate();
  } else {
    context.canvas = canvas;
    context.state_stack.set_delegate(context.canvas);
    PaintChildren(context);
    context.canvas = previous_canvas;
  }
  context.state_stack.set_delegate(previous_canvas);
}

}  // namespace clay
