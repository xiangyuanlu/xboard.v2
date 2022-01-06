#pragma once
#include <thread>

#include "../../../../../pkg/template/load_template.h"
#include "board.h"
class ISpotsCommandsBuilder
{
public:
    ISpotsCommandsBuilder(){};

    virtual ~ISpotsCommandsBuilder(){};

    virtual int BuildSpotsCommands(std::shared_ptr<BoardTemplate> board_template, std::shared_ptr<Board> board) = 0;
};
