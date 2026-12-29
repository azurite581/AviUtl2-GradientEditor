#pragma once

#include <compare>
#include <cstdint>
#include <vector>

#include "gradient/gradient_types.h"

namespace gradient {

struct Midpoint {
    float ratio = 0.5f;
    float pos   = 0.0f;

    auto operator<=>(const Midpoint&) const = default;
};

struct Marker {
    int64_t id   = 0;
    float pos    = 0.0f;
    Color4 value = {1.0f, 1.0f, 1.0f, 1.0f};
    Midpoint midpoint{};

    Marker() = default;
    Marker(int64_t id_, float pos_, const Color4& value_, float midpoint_ratio)
        : id{id_}, pos{pos_}, value{value_}, midpoint{midpoint_ratio, 0.0f}
    {
    }

    bool operator==(const Marker& o) const noexcept
    {
        return id == o.id && pos == o.pos && midpoint == o.midpoint && value == o.value;
    }
};

/// @brief マーカー配列および中間点の純粋なデータ操作クラス（GUI / 描画非依存）
class MarkerList {
public:
    MarkerList();
    explicit MarkerList(const std::vector<Marker>& markers);

    [[nodiscard]] const std::vector<Marker>& getMarkers() const noexcept { return m_markers; }
    [[nodiscard]] std::vector<Marker>& getMarkersMutable() noexcept { return m_markers; }
    [[nodiscard]] size_t size() const noexcept { return m_markers.size(); }

    [[nodiscard]] int64_t getMarkerIndexById(int64_t id) const;
    [[nodiscard]] int64_t getMarkerIdByIndex(int64_t index) const;

    [[nodiscard]] std::vector<Color4> getMarkerValues() const;
    [[nodiscard]] std::vector<float> getMarkerPositions() const;
    [[nodiscard]] std::vector<float> getMidpointRatios() const;

    [[nodiscard]] Color4 getMarkerValue(int64_t id) const;
    [[nodiscard]] float getMarkerPosition(int64_t id) const;
    [[nodiscard]] float getMidpointRatio(int64_t id) const;

    [[nodiscard]] int64_t getSelectedMarkerId() const noexcept { return m_selected_marker_id; }
    [[nodiscard]] int64_t getSelectedMidpointId() const noexcept { return m_selected_midpoint_id; }
    [[nodiscard]] Marker getSelectedMarkerData() const;
    [[nodiscard]] Color4 getSelectedMarkerValue() const;
    [[nodiscard]] float getSelectedMarkerPosition() const;
    [[nodiscard]] float getSelectedMidpointRatio() const;

    void setMarkers(const std::vector<Marker>& markers);
    void setMarkerValue(int64_t id, const Color4& value);
    void setMarkerPosition(int64_t id, float pos);
    void setMidpointRatio(int64_t id, float ratio);

    void setSelectedMarkerId(int64_t id) noexcept { m_selected_marker_id = id; }
    void setSelectedMidpointId(int64_t id) noexcept { m_selected_midpoint_id = id; }
    void setSelectedMarkerValue(const Color4& value);
    void setSelectedMarkerPosition(float pos);
    void setSelectedMidpointRatio(float ratio);

    void resetMarkers(const std::vector<Marker>& markers);
    void reverseMarkers();
    void resetMidpoints();

    void sortMarkersByPos();
    void sortMarkersById();

    void moveMarker(int64_t id, float new_pos);
    void moveMidpoint(int64_t id, float new_pos);
    int64_t addMarker(float marker_pos, const Color4& value, float midpoint_ratio = 0.5f);
    void addMarkerWithId(int64_t id, float marker_pos, const Color4& value, float midpoint_ratio = 0.5f);

    void deleteMarker(int64_t id);
    void deleteSelectedMarker();
    void distributeMarkersEvenly();
    void distributeMarkersAndMidpointsEvenly();

    void selectNextMarker();
    void selectBackMarker();

    void changeMarkerCount(uint32_t marker_count);
    void updateMidpointsPos();
    void reassignMarkerID();

    bool operator==(const MarkerList& other) const noexcept
    {
        return m_markers == other.m_markers;
    }

private:
    std::vector<Marker> m_markers;
    int64_t m_selected_marker_id   = 0;
    int64_t m_selected_midpoint_id = 0;
    int64_t m_marker_id_counter    = 2;
    Color4 m_default_value         = {1.0f, 1.0f, 1.0f, 1.0f};
};

}  // namespace gradient
