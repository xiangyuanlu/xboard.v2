#include "board_builder.h"
#include "iec61850_board.h"

class IEC61850BoardBuilder : public BoardBuilder {
 public:
  std::shared_ptr<Board> Build(BoardInfo &info);

  void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder);
};