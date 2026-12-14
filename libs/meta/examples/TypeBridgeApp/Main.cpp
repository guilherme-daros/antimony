#include "meta/Meta.hpp"
#include "meta/TypeBridge.hpp"

#include <iostream>
#include <tuple>

namespace shape {

struct CircleData {
  double radius = 1.0;
};
struct RectData {
  double w = 2.0, h = 3.0;
};
struct TriangleData {
  double base = 4.0, height = 5.0;
};

// Enums for TypeBridge should be contiguous and end with Count
enum Tag : std::size_t { Circle, Rect, Triangle, Count };

using Types = std::tuple<CircleData, RectData, TriangleData>;
using Bridge = sb::meta::TypeBridge<Tag, Types>;

// Static check to ensure Enum Count matches Tuple Size
static_assert(sb::meta::IsSynced<Tag, Types>);

}  // namespace shape

int main() {
  std::cout << "=== TypeBridge Example ===\n";

  // Create variant from enum
  auto s = shape::Bridge::from_enum(shape::Rect);
  if (!s) return 1;  // empty for a tag with no type, such as one read from the wire
  std::cout << "Tag of Rect variant: " << static_cast<int>(shape::Bridge::to_enum(*s)) << '\n';

  // Visit variant
  *s >> sb::meta::match{
           [](const shape::CircleData& c) { std::cout << "Circle r=" << c.radius << '\n'; },
           [](const shape::RectData& r) { std::cout << "Rect " << r.w << "x" << r.h << '\n'; },
           [](const shape::TriangleData& t) { std::cout << "Triangle b=" << t.base << " h=" << t.height << '\n'; }
       };

  return 0;
}
