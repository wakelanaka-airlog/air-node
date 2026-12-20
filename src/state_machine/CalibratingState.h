#pragma once

#include "NodeState.h"

// Runs a forced recalibration (SCD41 FRC) to the Node's pending
// CalibrationRequest, publishes the outcome and restarts through InitState.
class CalibratingState : public NodeState
{
public:
    CalibratingState(const CalibratingState&) = delete;
    CalibratingState& operator=(const CalibratingState&) = delete;

    static CalibratingState& getInstance();

    void enter(Node& node) override;
    void process(Node& node) override;
    void exit(Node& node) override;

private:
    CalibratingState() = default;
};
