#pragma once

#include <cstddef>
#include <vector>

namespace leadline
{

struct ChannelBed;
struct TensionOdtCache;

// Put the beds into the node list of a tension mesh as chains of free nodes and constrained edges (#258), so that no
// triangle edge can join the two walls of a channel. A link that would cross a line of the chart goes through a vertex
// of that line instead, or is left out. Charted nodes and lines stay as they are. A free vertex
// that lies on a link goes. The caller triangulates afterwards. Returns the number of nodes before the first of a bed.
std::size_t insertChannelBeds(const std::vector<ChannelBed> &beds, TensionOdtCache &cache);

// To be called on the finished triangulation. The solver, the confidence and the contour walk read every constrained
// edge as a line of the chart, with a hinge and slopes of its own. A bed is not one: its edges only shape the mesh.
void forgetBedEdges(TensionOdtCache &cache);

} // namespace leadline
