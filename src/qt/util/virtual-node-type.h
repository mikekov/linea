#pragma once

namespace Linea::UI {

/**
 * Types of virtual nodes that don't correspond to actual SPObjects.
 */
enum class VirtualNodeType {
    None,      // Not a virtual node - backed by SPObject
    Document,  // "Document properties" root virtual node
    Display,   // Display settings from namedview
    Pages,     // Pages collection
    Swatches,  // Swatch definitions (CSS vars) from global <style> elements
               // not used, folded into Styles node at the moment
    Styles,    // Styles collection; all reusable CSS styles
    Symbols,   // Symbols collection in the document
    About,     // Combined title + metadata
    Grids,     // Grids collection
    Guides,    // Guides collection
    Resources, // Document resources (show statistics)
};

} // namespace Linea::UI
