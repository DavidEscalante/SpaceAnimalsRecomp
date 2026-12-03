// macOS: the Arwing drawn live as lines on the loading screen (loading_live.cpp), from the shape that
// launcher/mac/arwing_mesh.py saved out of the player's own copy (loading/arwing.mesh). Metal, on its own thread:
// the main thread and the shader preparation are not waited for.
#pragma once
#ifdef __APPLE__
#include <string>

namespace hos {

struct LiveArwing;

// Reads the shape and prepares the pipelines on the system's graphics card; null if anything is missing.
LiveArwing* live_arwing_create(const std::string& mesh_path);
// A new CAMetalLayer (retained) for the drawing; the caller places it, then calls live_arwing_size.
void* live_arwing_layer(LiveArwing* a);
// The layer's side in pixels (main thread, at creation and when the window changes size).
void live_arwing_size(LiveArwing* a, int pixels);
void live_arwing_start(LiveArwing* a);
// Stops the drawing thread and frees everything, the layer included.
void live_arwing_destroy(LiveArwing* a);

// One still picture at loop position t (0..1) in a square of `side` pixels, as BGRA bytes: to compare with a render.
bool live_arwing_still(LiveArwing* a, double t, int side, void* bgra);

}  // namespace hos
#endif
