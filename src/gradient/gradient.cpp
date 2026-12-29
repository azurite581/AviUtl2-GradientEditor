#include "gradient/gradient.h"

namespace gradient {

Gradient::Gradient()
    : color_markers(defaultColorMarkers()),
      alpha_markers(defaultAlphaMarkers())
{
}

std::vector<Marker> Gradient::defaultColorMarkers()
{
    return {
        Marker(0, 0.0f, Color4{0.0f, 0.0f, 0.0f, 1.0f}, 0.5f),
        Marker(1, 1.0f, Color4{1.0f, 1.0f, 1.0f, 1.0f}, 0.5f),
    };
}

std::vector<Marker> Gradient::defaultAlphaMarkers()
{
    return {
        Marker(0, 0.0f, Color4{0.0f, 0.0f, 0.0f, 1.0f}, 0.5f),
        Marker(1, 1.0f, Color4{0.0f, 0.0f, 0.0f, 1.0f}, 0.5f),
    };
}

void Gradient::resetColorToDefault()
{
    color_markers.resetMarkers(defaultColorMarkers());
    color_space = 0;
    interp_dir  = 0;
    blur_width  = 1.0f;
}

void Gradient::resetAlphaToDefault()
{
    alpha_markers.resetMarkers(defaultAlphaMarkers());
    alpha_blur_width = 1.0f;
}

}  // namespace gradient
