#include "car_avatar.h"

#include "core/transform.h"

namespace oac::app {

void CarAvatar::readVideoIni(const config::Ini* vi) {
    lockVirtualSteer = false;
    hideArmsInCockpit = false;
    if (!vi || !vi->hasSection("ASSETTOCORSA")) return;
    lockVirtualSteer = vi->getInt("ASSETTOCORSA", "LOCK_STEER").value_or(0) != 0;
    hideArmsInCockpit = vi->getInt("ASSETTOCORSA", "HIDE_ARMS").value_or(0) != 0;
    hideSteer = vi->getInt("ASSETTOCORSA", "HIDE_STEER").value_or(0) != 0;
}

void CarAvatar::initGraphicSteerLock(const config::Ini* gp) {
    graphicSteerLockDegrees = physics ? physics->steerLock() : 0.0f;
    if (!gp) return;
    const float maxDeg = gp->getFloat("STEER_ANIMATION", "MAX_DEGREES").value_or(0.0f);
    if (maxDeg != 0.0f && maxDeg < graphicSteerLockDegrees) graphicSteerLockDegrees = maxDeg;
}

float CarAvatar::getGraphicSteerDeg() const {
    // physicsState.steer = controls.steer · steerLock (Car::getPhysicsState);
    // without a physics car the original returns physicsState.steer.
    if (!physics) return 0.0f;
    return (physics->physicsStateSteer() / physics->steerLock()) * graphicSteerLockDegrees;
}

void CarAvatar::update(const CarAvatarFrame& f) {
    // The steering wheel: unless lockVirtualSteer on board,
    // steerTransformHR = XMMatrixMultiply(createFromAxisAngle((0,0,1),
    // getGraphicSteerDeg() · 0.017453f (0x3c8ef998)), orgSteerMatrix); else
    // orgSteerMatrix.
    const float graphicSteerDeg = getGraphicSteerDeg();
    if (steerTransformHR) {
        if (!lockVirtualSteer || !f.onBoard)
            steerTransformHR->matrix =
                core::mulXM(core::createFromAxisAngle({0.0f, 0.0f, 1.0f}, graphicSteerDeg * 0.0174530004f), orgSteerMatrix);
        else
            steerTransformHR->matrix = orgSteerMatrix;
    }
    // With lockVirtualSteer each driver's lockAnimation = on board (and the
    // locked position on board); HR active iff isDriverHR, LR the other.
    if (lockVirtualSteer)
        for (DriverModel* d : {driverModel_HR, driverModel_LR})
            if (d) {
                d->lockAnimation = f.onBoard;
                if (f.onBoard) d->setLockedPosition();
            }
    if (driverModel_HR) driverModel_HR->driverRoot->isActive = isDriverHR;
    if (driverModel_LR) driverModel_LR->driverRoot->isActive = !isDriverHR;
    // The shown driver: car 0 in eStart → hidden (CarAnimations opens the
    // door — the caller's); else shown unless eDash, the steer transform
    // with it; HIDE_ARMS / HIDE_STEER hide it on board.
    if (DriverModel* d = isDriverHR ? driverModel_HR : driverModel_LR) {
        if (f.cameraMode == CameraMode::Start) {
            d->setVisible(false);
        } else {
            d->setVisible(!f.dash);
            if (steerTransformHR) steerTransformHR->isActive = !f.dash;
            if (hideArmsInCockpit) d->setVisible(!f.onBoard);
            if (hideSteer) {
                d->setVisible(!f.onBoard);
                if (steerTransformHR) steerTransformHR->isActive = !f.onBoard;
            }
        }
    }
    // DriverModel::update, both (game objects of the CarAvatar, after its
    // own update).
    if (!physics) return;
    DriverCarState ds;
    ds.graphicSteerDeg = graphicSteerDeg;
    ds.world = f.worldMatrix;
    ds.accG = physics->accG();
    ds.gear = physics->drivetrain().currentGear;                            // Car::getPhysicsState
    ds.maxGear = static_cast<int>(physics->drivetrain().gears.size()) - 2; // CarAvatar::initPhysics (physicsInfo.maxGear)
    ds.engineRPM = physics->drivetrain().getEngineRPM();
    ds.gas = physics->controls.gas;
    ds.speed = physics->getSpeed();
    for (DriverModel* d : {driverModel_HR, driverModel_LR})
        if (d) d->update(f.dt, ds, f.sceneCamera, f.onBoard);
}

} // namespace oac::app
