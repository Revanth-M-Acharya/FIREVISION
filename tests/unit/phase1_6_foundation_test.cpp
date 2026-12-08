#include "test_harness.hpp"

#include <type_traits>

#include "firevision/algorithms/graph/igraph_search.hpp"
#include "firevision/algorithms/localization/ilocalizer.hpp"
#include "firevision/algorithms/optimization/ipath_optimizer.hpp"
#include "firevision/algorithms/perception/iperception.hpp"
#include "firevision/algorithms/planning/iplanner.hpp"
#include "firevision/algorithms/prediction/ipredictors.hpp"
#include "firevision/algorithms/routing/iroute_planner.hpp"
#include "firevision/algorithms/utilities/ialgorithm_verifier.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/graph/graph.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/spatial/spatial.hpp"
#include "firevision/state_machine/state_machine.hpp"
#include "firevision/units/units.hpp"
#include "firevision/validation/validation.hpp"

int main() {
    using namespace firevision;

    // 1. Units: distinct strong types, constexpr arithmetic, comparison.
    static_assert(!std::is_same_v<units::Temperature, units::Pressure>,
                  "Distinct physical quantities must not be interchangeable");
    constexpr units::Temperature t1(300.0);
    constexpr units::Temperature t2(350.0);
    static_assert((t2 - t1).value() == 50.0, "Temperature subtraction mismatch");

    const units::Distance dist(12.5);
    const units::Speed spd(1.5);
    const units::Velocity vel(-2.0);
    const units::Time dur(10.0);
    const units::Mass mass(75.0);
    const units::Area area(100.0);
    const units::Volume vol(300.0);
    const units::SmokeDensity smoke(0.25);
    const units::GasConcentration gas(15.0);
    const units::Visibility vis(25.0);
    const units::Humidity hum(45.0);
    const units::Pressure pres(101325.0);
    FV_ASSERT(dist.value() == 12.5 && spd.value() == 1.5 && vel.value() == -2.0);
    FV_ASSERT(dur.value() == 10.0 && mass.value() == 75.0 && area.value() == 100.0);
    FV_ASSERT(vol.value() == 300.0 && smoke.value() == 0.25 && gas.value() == 15.0);
    FV_ASSERT(vis.value() == 25.0 && hum.value() == 45.0 && pres.value() == 101325.0);

    // 2. Geometry: immutable value objects & constexpr checks.
    constexpr geometry::Point2D p2{1.0, 2.0};
    constexpr geometry::Point3D p3{1.0, 2.0, 3.0};
    constexpr geometry::Vector2D v2a{1.0, 0.0};
    constexpr geometry::Vector2D v2b{0.0, 1.0};
    static_assert(v2a.dot(v2b) == 0.0, "Orthogonal dot product must be zero");

    constexpr geometry::BoundingBox box{{0.0, 0.0, 0.0}, {10.0, 10.0, 10.0}};
    static_assert(box.contains(p3), "Point should lie inside bounding box");

    const geometry::Size2D s2{units::Distance(4.0), units::Distance(5.0)};
    const geometry::Size3D s3{units::Distance(4.0), units::Distance(5.0), units::Distance(3.0)};
    const geometry::Rectangle rect{p2, s2};
    const geometry::LineSegment seg{p3, {4.0, 5.0, 6.0}};
    const geometry::Polygon poly{{p2, {3.0, 4.0}, {5.0, 0.0}}};
    const geometry::Circle circ{p2, units::Distance(2.0)};
    const geometry::Transform2D tf2{};
    const geometry::Transform3D tf3{};
    const auto ang = geometry::Angle::from_radians(1.57);
    const geometry::Direction dir{};
    const geometry::GridCoordinate gc{1, 2, 0};
    const geometry::WorldCoordinate wc{p3};
    const geometry::BuildingCoordinate bc{p3};
    const geometry::FloorCoordinate fc{1, p2};
    const geometry::RoomCoordinate rc{42U, p2};
    FV_ASSERT(rect.size.width.value() == 4.0 && s3.height.value() == 3.0);
    FV_ASSERT(seg.end.z == 6.0 && poly.vertices.size() == 3U && circ.radius.value() == 2.0);
    FV_ASSERT(tf2.matrix[0] == 1.0 && tf3.matrix[0] == 1.0 && ang.radians > 1.5);
    FV_ASSERT(dir.unit_vector.dx == 1.0 && gc.iy == 2);
    FV_ASSERT(wc.kFrame == geometry::CoordinateFrame::World);
    FV_ASSERT(bc.kFrame == geometry::CoordinateFrame::Building);
    FV_ASSERT(fc.floor_index == 1 && rc.room_id == 42U);

    // 3. Graph framework: Directed & Undirected structures (no search algorithms).
    graph::DirectedGraph<> dg;
    dg.add_node(graph::GraphNode<>{graph::NodeId{1U}, 100U});
    dg.add_node(graph::GraphNode<>{graph::NodeId{2U}, 200U});
    dg.add_edge(graph::GraphEdge<>{graph::EdgeId{10U}, graph::NodeId{1U}, graph::NodeId{2U}, 3.5});
    FV_ASSERT(dg.node_count() == 2U && dg.edge_count() == 1U);
    FV_ASSERT(dg.edges_from(graph::NodeId{1U}).size() == 1U);
    FV_ASSERT(dg.edges_from(graph::NodeId{2U}).empty());

    graph::UndirectedGraph<> ug;
    ug.add_node(graph::GraphNode<>{graph::NodeId{1U}, 100U});
    ug.add_node(graph::GraphNode<>{graph::NodeId{2U}, 200U});
    ug.add_edge(graph::GraphEdge<>{graph::EdgeId{11U}, graph::NodeId{1U}, graph::NodeId{2U}, 2.0});
    FV_ASSERT(ug.edges_from(graph::NodeId{1U}).size() == 1U);
    FV_ASSERT(ug.edges_from(graph::NodeId{2U}).size() == 1U);

    // 4. State Machine & Validation & Serialization & Spatial compile-time checks.
    state_machine::StateId st_a{1U};
    state_machine::StateId st_b{2U};
    FV_ASSERT(st_a < st_b);

    validation::ValidationReport report;
    report.add(validation::ValidationResult{true, "NonNegativeDistance", "ok"});
    FV_ASSERT(report.is_valid());
    report.add(validation::ValidationResult{false, "MaxPressure", "exceeded"});
    FV_ASSERT(!report.is_valid());

    spatial::SpatialQuery sq{p3, units::Distance(5.0), 10U};
    FV_ASSERT(sq.max_results == 10U);

    constexpr serialization::ContractVersion ser_ver{1U, 0U, 0U};
    static_assert(ser_ver.major == 1U, "Expected major version 1");

    return 0;
}
