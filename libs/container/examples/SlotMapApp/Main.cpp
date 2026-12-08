#include "container/SlotMap.hpp"
#include <iostream>
#include <string>

struct Entity {
  std::string name;
  int health;
};

int main() {
  std::cout << "=== SlotMap Example ===\n";

  sb::container::SlotMap<Entity, 100> entities;

  // Add entities
  auto player = entities.emplace("Player", 100);
  auto enemy = entities.emplace("Enemy", 50);

  // Access via Ref (handle)
  if (entities.is_valid(player)) {
    std::cout << "Player found: " << entities[player].name << " HP=" << entities[player].health << "\n";
  }

  // Iterate over children (SlotMap supports tree relationships)
  entities.attach(player, enemy);
  std::cout << "Children of Player:\n";
  for (auto& child : entities.childrenOf(player)) {
    std::cout << "  - " << child.name << "\n";
  }

  // Remove entity
  entities.rem(enemy);
  std::cout << "Is enemy valid after removal? " << (entities.is_valid(enemy) ? "Yes" : "No") << "\n";

  return 0;
}
