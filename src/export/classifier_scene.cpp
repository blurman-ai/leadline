#include "export/classifier_scene.h"

#include <array>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "export/mesh_faces.h"
#include "geomorph/feature_support.h"

namespace leadline
{

namespace
{

// 8 classifier layers in fixed order (determinism). uncertain — muted shade.
enum ClsLayer
{
  kChannel,
  kChannelUnc,
  kRidge,
  kRidgeUnc,
  kBank,
  kPit,
  kSlope,
  kFlat,
  kClsCount
};

const char *clsName(int i)
{
  static const char *names[kClsCount] = {"classifier/Channel",
                                         "classifier/Channel (uncert.)",
                                         "classifier/Ridge",
                                         "classifier/Ridge (uncert.)",
                                         "classifier/Bank",
                                         "classifier/Pit",
                                         "classifier/Slope (background)",
                                         "classifier/Flat (background)"};
  return names[i];
}

const char *clsColor(int i)
{
  static const char *cols[kClsCount] = {"#1f78ff", "#7fa6d8", "#ff7a1a", "#d8a884",
                                        "#ffb300", "#d946ef", "#6b7480", "#8fd3a8"};
  return cols[i];
}

// Layer index for face label accounting for support (Channel/Ridge unsupported -> uncertain). -1 = skip.
int clsLayerOf(BathyFeature label, bool supported)
{
  switch (label)
  {
  case BathyFeature::Channel:
    return supported ? kChannel : kChannelUnc;
  case BathyFeature::Ridge:
    return supported ? kRidge : kRidgeUnc;
  case BathyFeature::Bank:
    return kBank;
  case BathyFeature::Pit:
    return kPit;
  case BathyFeature::Slope:
    return kSlope;
  case BathyFeature::Flat:
    return kFlat;
  default:
    return -1; // Unknown/Wall — Wall already drawn by source (map/walls / addVerticalWallFaces)
  }
}

// Face count per merged class (Channel/Ridge fold in their uncertain variants) — keepable single-source
// diagnostic so the #108 network's effect on the classifier is visible on every scene export.
void logFaceCensus(const std::vector<BathyFeature> &labels)
{
  std::array<int, kClsCount> counts{};
  for (const BathyFeature label : labels)
  {
    const int ly = clsLayerOf(label, true);
    if (ly >= 0)
    {
      ++counts[static_cast<std::size_t>(ly)];
    }
  }
  std::fprintf(stderr, "  classifier faces (%d total): Channel=%d Ridge=%d Bank=%d Pit=%d Slope=%d Flat=%d (#108)\n",
               static_cast<int>(labels.size()), counts[kChannel] + counts[kChannelUnc],
               counts[kRidge] + counts[kRidgeUnc], counts[kBank], counts[kPit], counts[kSlope], counts[kFlat]);
}

} // namespace

void emitClassifierScene(Probe &probe, const Stage4Mesh &mesh)
{
  const StageScope s = probe.stage("geomorph");
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  const Support sup = makeSupport(mesh, chartLevelsUnique(mesh.chart));
  std::array<std::vector<Vec3>, kClsCount> faces;
  for (int f = 0; f < static_cast<int>(labels.size()); ++f)
  {
    const BathyFeature label = labels[static_cast<std::size_t>(f)];
    const int ly = clsLayerOf(label, featureSupported(mesh, f, sup));
    if (ly >= 0)
    {
      pushWorldFace(faces[static_cast<std::size_t>(ly)], mesh, f);
    }
  }
  logFaceCensus(labels);
  for (int i = 0; i < kClsCount; ++i)
  {
    if (!faces[static_cast<std::size_t>(i)].empty())
    {
      probe.addFaces(faces[static_cast<std::size_t>(i)], Attr{clsName(i), clsColor(i), 0, ""});
    }
  }
}

} // namespace leadline
