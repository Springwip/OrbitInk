#pragma once
// The panel's supply, which a test can fail.
#include <cstdint>
extern "C" {
#include <epd_board.h>
}
namespace freeink::metalioplus {
constexpr int DEFAULT_VCOM_MV = 1200;
const EpdBoardDefinition& epdBoard();
bool panelPowerGood();
bool panelPowerLinesWritten();
}  // namespace freeink::metalioplus
