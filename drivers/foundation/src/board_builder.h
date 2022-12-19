
#pragma once
#include "board.h"
#include "spots_commands_builder.h"

class IBoardBuilder
{
public:
    IBoardBuilder(){};

    virtual ~IBoardBuilder(){};

    virtual std::shared_ptr<Board> Build(BoardInfo &info) = 0;

    virtual void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder) = 0;

protected:
    std::shared_ptr<ISpotsCommandsBuilder> builder_;
};

class BoardBuilder : public IBoardBuilder
{
public:
  std::shared_ptr<Board> Build(BoardInfo &info) override;

  void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder) override;

};
