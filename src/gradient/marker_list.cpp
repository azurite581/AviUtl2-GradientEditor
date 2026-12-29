#include "gradient/marker_list.h"

#include <algorithm>
#include <iterator>
#include <ranges>

namespace gradient {

MarkerList::MarkerList()
{
    m_markers.emplace_back(0, 0.0f, Color4{0.0f, 0.0f, 0.0f, 1.0f}, 0.5f);
    m_markers.emplace_back(1, 1.0f, Color4{1.0f, 1.0f, 1.0f, 1.0f}, 0.5f);
    updateMidpointsPos();
}

MarkerList::MarkerList(const std::vector<Marker>& markers)
{
    resetMarkers(markers);
}

int64_t MarkerList::getMarkerIndexById(int64_t id) const
{
    auto it = std::ranges::find_if(m_markers, [id](const Marker& m) { return m.id == id; });
    if (it != m_markers.end()) {
        return static_cast<int64_t>(std::distance(m_markers.begin(), it));
    }
    return -1;
}

int64_t MarkerList::getMarkerIdByIndex(int64_t index) const
{
    if (index < 0 || index >= static_cast<int64_t>(std::ssize(m_markers))) {
        return -1;
    }
    return m_markers[static_cast<size_t>(index)].id;
}

std::vector<Color4> MarkerList::getMarkerValues() const
{
    std::vector<Color4> values;
    values.reserve(m_markers.size());
    for (const auto& marker : m_markers) {
        values.push_back(marker.value);
    }
    return values;
}

std::vector<float> MarkerList::getMarkerPositions() const
{
    std::vector<float> positions;
    positions.reserve(m_markers.size());
    for (const auto& marker : m_markers) {
        positions.push_back(marker.pos);
    }
    return positions;
}

std::vector<float> MarkerList::getMidpointRatios() const
{
    std::vector<float> ratios;
    ratios.reserve(m_markers.size());
    for (const auto& marker : m_markers) {
        ratios.push_back(marker.midpoint.ratio);
    }
    return ratios;
}

Color4 MarkerList::getMarkerValue(int64_t id) const
{
    auto idx = getMarkerIndexById(id);
    if (idx == -1) return {};
    return m_markers[static_cast<size_t>(idx)].value;
}

float MarkerList::getMarkerPosition(int64_t id) const
{
    auto idx = getMarkerIndexById(id);
    if (idx == -1) return 0.0f;
    return m_markers[static_cast<size_t>(idx)].pos;
}

float MarkerList::getMidpointRatio(int64_t id) const
{
    auto idx = getMarkerIndexById(id);
    if (idx == -1) return 0.5f;
    return m_markers[static_cast<size_t>(idx)].midpoint.ratio;
}

Marker MarkerList::getSelectedMarkerData() const
{
    auto idx = getMarkerIndexById(m_selected_marker_id);
    if (idx == -1) return Marker{};
    return m_markers[static_cast<size_t>(idx)];
}

Color4 MarkerList::getSelectedMarkerValue() const
{
    auto idx = getMarkerIndexById(m_selected_marker_id);
    if (idx == -1) return m_default_value;
    return m_markers[static_cast<size_t>(idx)].value;
}

float MarkerList::getSelectedMarkerPosition() const
{
    auto idx = getMarkerIndexById(m_selected_marker_id);
    if (idx == -1) return 0.0f;
    return m_markers[static_cast<size_t>(idx)].pos;
}

float MarkerList::getSelectedMidpointRatio() const
{
    auto idx = getMarkerIndexById(m_selected_midpoint_id);
    if (idx == -1) return 0.5f;
    return m_markers[static_cast<size_t>(idx)].midpoint.ratio;
}

void MarkerList::setMarkers(const std::vector<Marker>& markers)
{
    m_markers = markers;
    updateMidpointsPos();
}

void MarkerList::setMarkerValue(int64_t id, const Color4& value)
{
    auto idx = getMarkerIndexById(id);
    if (idx == -1) return;
    m_markers[static_cast<size_t>(idx)].value = value;
}

void MarkerList::setMarkerPosition(int64_t id, float pos)
{
    auto idx = getMarkerIndexById(id);
    if (idx == -1) return;
    m_markers[static_cast<size_t>(idx)].pos = pos;
}

void MarkerList::setMidpointRatio(int64_t id, float ratio)
{
    auto idx = getMarkerIndexById(id);
    if (idx == -1) return;
    m_markers[static_cast<size_t>(idx)].midpoint.ratio = ratio;
}

void MarkerList::setSelectedMarkerValue(const Color4& value)
{
    auto idx = getMarkerIndexById(m_selected_marker_id);
    if (idx == -1) return;
    m_markers[static_cast<size_t>(idx)].value = value;
}

void MarkerList::setSelectedMarkerPosition(float pos)
{
    moveMarker(m_selected_marker_id, std::clamp(pos, 0.0f, 1.0f));
}

void MarkerList::setSelectedMidpointRatio(float ratio)
{
    auto idx = getMarkerIndexById(m_selected_midpoint_id);
    if (idx == -1) return;
    m_markers[static_cast<size_t>(idx)].midpoint.ratio = std::clamp(ratio, 0.0f, 1.0f);
    updateMidpointsPos();
}

void MarkerList::resetMarkers(const std::vector<Marker>& markers)
{
    auto it = std::ranges::max_element(markers, {}, &Marker::id);
    if (it != markers.end()) {
        int64_t max_id         = it->id;
        m_markers              = markers;
        m_selected_marker_id   = markers.front().id;
        m_selected_midpoint_id = markers.front().id;
        m_marker_id_counter    = max_id + 1;
        updateMidpointsPos();
    }
}

void MarkerList::reverseMarkers()
{
    if (m_markers.size() < 2) return;

    auto right_midpoint_idx = getMarkerIndexById(m_selected_midpoint_id) + 1;
    auto right_midpoint_id  = m_selected_midpoint_id;

    std::vector<float> old_midpoints(m_markers.size() - 1);
    for (const auto& [i, marker] : m_markers | std::views::enumerate) {
        marker.pos = std::clamp(1.0f - marker.pos, 0.0f, 1.0f);
        if (static_cast<size_t>(i) < m_markers.size() - 1) {
            old_midpoints[static_cast<size_t>(i)] = marker.midpoint.ratio;
        }
        if (i == right_midpoint_idx) {
            right_midpoint_id = marker.id;
        }
    }

    std::ranges::reverse(old_midpoints);
    sortMarkersByPos();

    for (const auto& [i, marker] : m_markers | std::views::enumerate) {
        if (static_cast<size_t>(i) < m_markers.size() - 1) {
            setMidpointRatio(marker.id, std::clamp(1.0f - old_midpoints[static_cast<size_t>(i)], 0.0f, 1.0f));
        }
    }
    m_selected_midpoint_id = right_midpoint_id;
    updateMidpointsPos();
}

void MarkerList::resetMidpoints()
{
    for (const auto& [i, marker] : m_markers | std::views::enumerate) {
        if (static_cast<size_t>(i) < m_markers.size() - 1) {
            setMidpointRatio(marker.id, 0.5f);
        }
    }
    updateMidpointsPos();
}

void MarkerList::sortMarkersByPos()
{
    std::sort(m_markers.begin(), m_markers.end(),
              [](const Marker& a, const Marker& b) { return a.pos < b.pos; });
}

void MarkerList::sortMarkersById()
{
    std::sort(m_markers.begin(), m_markers.end(),
              [](const Marker& a, const Marker& b) { return a.id < b.id; });
}

void MarkerList::moveMarker(int64_t id, float new_pos)
{
    setMarkerPosition(id, new_pos);
    sortMarkersByPos();
    updateMidpointsPos();
}

void MarkerList::moveMidpoint(int64_t id, float new_pos)
{
    auto idx = getMarkerIndexById(id);
    if (idx < 0 || std::ssize(m_markers) - 1 <= idx) return;

    float left_pos  = m_markers[static_cast<size_t>(idx)].pos;
    float right_pos = m_markers[static_cast<size_t>(idx + 1)].pos;
    float range     = right_pos - left_pos;
    if (range <= 0.0001f) return;

    float ratio                                        = (new_pos - left_pos) / range;
    m_markers[static_cast<size_t>(idx)].midpoint.ratio = std::clamp(ratio, 0.0f, 1.0f);
    m_markers[static_cast<size_t>(idx)].midpoint.pos   = new_pos;

    updateMidpointsPos();
}

int64_t MarkerList::addMarker(float marker_pos, const Color4& value, float midpoint_ratio)
{
    const int64_t new_id = m_marker_id_counter++;
    addMarkerWithId(new_id, marker_pos, value, midpoint_ratio);
    return new_id;
}

void MarkerList::addMarkerWithId(int64_t id, float marker_pos, const Color4& value, float midpoint_ratio)
{
    Marker new_marker(id, marker_pos, value, midpoint_ratio);
    m_markers.push_back(new_marker);
    sortMarkersByPos();
    updateMidpointsPos();
}

void MarkerList::selectNextMarker()
{
    if (std::ssize(m_markers) < 2) return;

    auto idx = getMarkerIndexById(m_selected_marker_id);
    if (idx == -1) return;

    ++idx;
    if (idx < std::ssize(m_markers)) {
        m_selected_marker_id = m_markers[static_cast<size_t>(idx)].id;
    } else {
        m_selected_marker_id = m_markers.front().id;
    }
    m_selected_midpoint_id = m_selected_marker_id;
}

void MarkerList::selectBackMarker()
{
    if (std::ssize(m_markers) < 2) return;

    auto idx = getMarkerIndexById(m_selected_marker_id);
    if (idx == -1) return;

    --idx;
    if (idx >= 0) {
        m_selected_marker_id = m_markers[static_cast<size_t>(idx)].id;
    } else {
        m_selected_marker_id = m_markers.back().id;
    }
    m_selected_midpoint_id = m_selected_marker_id;
}

void MarkerList::deleteMarker(int64_t id)
{
    if (std::ssize(m_markers) <= 2) return;

    auto idx = getMarkerIndexById(id);
    if (idx == -1) return;

    m_markers.erase(m_markers.begin() + idx);

    updateMidpointsPos();
    reassignMarkerID();

    if (idx < std::ssize(m_markers)) {
        m_selected_marker_id = m_markers[static_cast<size_t>(idx)].id;
    } else {
        m_selected_marker_id = m_markers.back().id;
    }

    if (getMarkerIndexById(m_selected_midpoint_id) == -1 ||
        getMarkerIndexById(m_selected_midpoint_id) >= std::ssize(m_markers) - 1) {
        m_selected_midpoint_id = m_markers.front().id;
    }
}

void MarkerList::deleteSelectedMarker()
{
    deleteMarker(m_selected_marker_id);
}

void MarkerList::distributeMarkersEvenly()
{
    const auto count = std::ssize(m_markers);
    if (count < 2) return;
    for (const auto& [i, marker] : m_markers | std::views::enumerate) {
        moveMarker(marker.id, static_cast<float>(i) / static_cast<float>(count - 1));
    }
}

void MarkerList::distributeMarkersAndMidpointsEvenly()
{
    distributeMarkersEvenly();
    const auto count = std::ssize(m_markers);
    for (const auto& [i, marker] : m_markers | std::views::enumerate) {
        if (i < count - 1) {
            moveMidpoint(marker.id, static_cast<float>(i + 1) / static_cast<float>(count));
        }
    }
}

void MarkerList::changeMarkerCount(uint32_t marker_count)
{
    if (marker_count < 2) return;

    uint32_t cur_marker_count = static_cast<uint32_t>(m_markers.size());
    if (marker_count == cur_marker_count) {
        return;
    }

    if (marker_count > cur_marker_count) {
        for (uint32_t i = 0; i < marker_count - cur_marker_count; ++i) {
            addMarker(0.0f, Color4{1.0f, 1.0f, 1.0f, 1.0f}, 0.5f);
        }
    } else {
        for (uint32_t i = 0; i < cur_marker_count - marker_count; ++i) {
            if (!m_markers.empty()) {
                deleteMarker(getMarkerIdByIndex(static_cast<int64_t>(m_markers.size()) - 1));
            }
        }
    }

    sortMarkersByPos();
    updateMidpointsPos();
}

void MarkerList::updateMidpointsPos()
{
    for (int32_t i = 0; i < static_cast<int32_t>(std::ssize(m_markers)) - 1; ++i) {
        float left_pos  = m_markers[static_cast<size_t>(i)].pos;
        float right_pos = m_markers[static_cast<size_t>(i + 1)].pos;
        float ratio     = m_markers[static_cast<size_t>(i)].midpoint.ratio;

        m_markers[static_cast<size_t>(i)].midpoint.pos = left_pos + (right_pos - left_pos) * ratio;
    }
}

void MarkerList::reassignMarkerID()
{
    sortMarkersById();

    for (const auto& [i, marker] : m_markers | std::views::enumerate) {
        marker.id = static_cast<int64_t>(i);
    }
    m_marker_id_counter = static_cast<int64_t>(m_markers.size());

    sortMarkersByPos();
}

}  // namespace gradient
