#pragma once

// CarNodeSorter (acs.pdb, 0xf8 bytes): Sim::carsNode ("CARS"), the node the
// cars' CARNODEs hang under, re-ordered every Sim::update so the car the
// camera shows is drawn last. docs/functions/acs.md, "CarNodeSorter".

#include "render/scene.h"

#include <map>
#include <memory>

namespace oac::app {

class CarAvatar;

class CarNodeSorter : public render::Node {
public:
    // CarNodeSorter(name) (0x14006bb60): Node(name), the map empty, `sim`.
    explicit CarNodeSorter(std::string name) : render::Node(std::move(name)) {}
    // addCar(node, car) (0x14006bdf0): addChild (vtable +8), then
    // cars[node] = car.
    void addCar(std::unique_ptr<render::Node> node, const CarAvatar* car);
    // sort() (0x14006be30). The original reads `sim->cameraManager->
    // currentGlobalCameraIndex` (ACCameraManager +0xdc) itself; ours takes
    // it. Each child's priority (Node +0xb0) = 10 when its car's
    // CarAvatar::getGuid() equals that index, else 0; then the children
    // sorted by `a->priority < b->priority` (the lambda dd0236c3…, inlined
    // in _Insertion_sort1 0x14006b2e0: CMP [+0xb0], JGE).
    void sort(int currentGlobalCameraIndex);

    std::map<const render::Node*, const CarAvatar*> cars; // 0xe0
    // 0xf0 sim: not kept (sort's one read, the camera index, is its argument).
};

} // namespace oac::app
