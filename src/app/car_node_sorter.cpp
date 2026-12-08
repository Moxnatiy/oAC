#include "car_node_sorter.h"

#include "car_avatar.h"

#include <algorithm>
#include <cassert>

namespace oac::app {

void CarNodeSorter::addCar(std::unique_ptr<render::Node> node, const CarAvatar* car) {
    const render::Node* key = node.get();
    addChild(std::move(node));
    cars[key] = car;
}

void CarNodeSorter::sort(int currentGlobalCameraIndex) {
    for (const std::unique_ptr<render::Node>& child : nodes) {
        // cars[child] (operator[]: a child never added through addCar gets
        // a null car, and the original's getGuid would read through it —
        // every child here comes through addCar).
        const CarAvatar* car = cars[child.get()];
        assert(car);
        // CarAvatar::getGuid (0x1400d3500): guid (+0x1158). 10 / 0: sort's
        // immediates.
        child->priority = car->guid == currentGlobalCameraIndex ? 10 : 0;
    }
    // std::_Sort (0x14006b7a0) with ISORT_MAX 32: up to 32 children an
    // insertion sort, which keeps equal priorities in their order —
    // stable_sort's order. Past 32 its introsort is not stable (not ported:
    // docs/not-ported.md).
    std::stable_sort(nodes.begin(), nodes.end(),
                     [](const std::unique_ptr<render::Node>& a, const std::unique_ptr<render::Node>& b) {
                         return a->priority < b->priority;
                     });
}

} // namespace oac::app
