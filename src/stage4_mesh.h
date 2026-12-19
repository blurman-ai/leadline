#pragma once

#include <memory>

#include "chart.h"
#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/c1_surface.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline
{

// Assembled Stage-4 surface: CDT-TIN + DCEL + anisotropic field + quantizer + source
// sparse chart. Single source for CLI stage4 and viewer — so measured and displayed
// surfaces are the same (passive data carrier).
struct Stage4Mesh
{
  TinField tin;
  Dcel dcel;
  AnisoField af;
  Quantizer quant;
  SparseChart chart;
  std::shared_ptr<const C1Surface> c1;
};

} // namespace leadline
