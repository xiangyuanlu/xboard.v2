#include "board_state.h"

BoardState::BoardState() {}
BoardState::BoardState(const std::string& params) {}
XbrotherStatus BoardState::Value() { return xSts_; }

void BoardState::SetCommandState(Command& cmd) {}