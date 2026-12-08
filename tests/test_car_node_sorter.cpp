// CarNodeSorter (docs/functions/acs.md, "CarNodeSorter"): addCar
// (0x14006bdf0) hangs the car's node under CARS and maps it to the car;
// sort (0x14006be30) gives the car whose guid is the camera index priority
// 10, the others 0, and orders the children by priority — equal
// priorities keep their order (the insertion sort of std::_Sort).

#include "car_avatar.h"
#include "car_node_sorter.h"
#include "check.h"

#include <memory>

using namespace oac;

int main() {
    app::CarAvatar cars[3];
    app::CarNodeSorter sorter("CARS");
    const char* names[3] = {"CAR0", "CAR1", "CAR2"};
    for (int i = 0; i < 3; ++i) {
        cars[i].guid = i;
        sorter.addCar(std::make_unique<render::Node>(names[i]), &cars[i]);
    }
    CHECK(sorter.nodes.size() == 3 && sorter.cars.size() == 3);
    CHECK(sorter.nodes[1]->getParent() == &sorter);

    sorter.sort(1); // car 1 last, cars 0 and 2 in their order
    CHECK(sorter.nodes[0]->name == "CAR0" && sorter.nodes[1]->name == "CAR2" && sorter.nodes[2]->name == "CAR1");
    CHECK(sorter.nodes[2]->priority == 10 && sorter.nodes[0]->priority == 0 && sorter.nodes[1]->priority == 0);

    sorter.sort(0); // car 0 last; 2 and 1 keep their order
    CHECK(sorter.nodes[0]->name == "CAR2" && sorter.nodes[1]->name == "CAR1" && sorter.nodes[2]->name == "CAR0");

    sorter.sort(7); // no car: all 0, the order kept
    CHECK(sorter.nodes[0]->name == "CAR2" && sorter.nodes[2]->name == "CAR0" && sorter.nodes[2]->priority == 0);
    return CHECK_RESULT();
}
