#include "board_builder.h"
#include "iec61850_board.h"

class IEC61850BoardBuilder : public IBoardBuilder {
 public:
  std::shared_ptr<Board> Build(BoardInfo &info) override;

  void SetSpotsCommandsBuilder(
      std::shared_ptr<ISpotsCommandsBuilder> builder) override;
};