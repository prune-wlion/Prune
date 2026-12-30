#pragma once
#include "interior_sensor.h"

namespace prune::terrain {
// One bounded sibling group. Areas are structural containers, tools are
// terminal toolbar/tab strip rectangles, covers are all other siblings.
struct ShellSection {
    Box parent;
    std::vector<Box> areas, tools, covers;
};
// Only top-level layout groups are passed here. No accessibility objects,
// identifiers, document data or user text enter the navigation system.
struct ShellLayout {
    Box client;
    std::vector<Box> bands, columns, covers;
    std::vector<ShellSection> sections{};
};
// Browser chrome is above the document boundary. These boxes are measured
// outside the page tree. Neither names nor child objects enter this model.
struct BrowserLayout {
    Box client;
    std::vector<Box> tools, tabs, panels, covers;
    std::vector<ShellSection> sections;
};
bool browserParts(const BrowserLayout&,int dpi,std::vector<InteriorPart>& out);
// Only two coincident hits on an inset structural group can make a rail.
Box dockRail(Box host,Box left,Box right,int dpi);
void sectionParts(const ShellSection& section,int dpi,Window prefix,std::vector<InteriorPart>& out);
bool shellParts(const ShellLayout& shell,int dpi,std::vector<InteriorPart>& out);
}
