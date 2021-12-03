#pragma once

#include <string>

//设备中断策略类型
//IRTCommandError: 连续通信异常次数
//IRTCommandFailed: 连续不回包次数
//IRTSpotError: 连续通信异常测点占比,
enum InterruptRule : unsigned char
{
    IRTCommandError = 1,
    IRTCommandFailed,
    IRTSpotError
};

struct BoardStatus
{
    std::string resource_id;
    std::string name;
    bool is_collect;
    int status;
    int error_code;
};

struct BoardInfo
{
    bool is_collect;
    XbrotherStatus status;
    InterruptRule rule;
    unsigned char rule_param;
    int current_failed_count;
    int collect_limit;
    int retry_times; //从点表获取
    int64_t timestamp;
    string resource_id;
    string name;
    string private_info;

    BoardInfo() : status(XbrotherStatus::StopCollect),
                  rule(IRTCommandError),
                  rule_param(5),
                  current_failed_count(0),
                  timestamp(std::time(nullptr)),
                  is_collect(false),
                  collect_limit(1000),
                  retry_times(1)
    {
    }
};

class Board
{
public:
    Board() = delete;

    Board(mutex *lock);

    ~Board();

    const shared_ptr<BoardInfo> &getInfo() const;

    const shared_ptr<BoardStatus> &getStatus() const;

    const list<shared_ptr<CommandInfo>> &getReadCommands() const;

    void SetInterruptRule(const string &param);

    void AddReadSpot(const shared_ptr<Spot> &spot);

    void AddWriteSpot(const shared_ptr<Spot> &spot);

    void GetReadSpots(list<shared_ptr<xbrother::publisher::ISpotInfo>> &spots);

    void GetWriteSpots(list<shared_ptr<xbrother::publisher::ISpotInfo>> &spots);

    int GetReadCommandSize();

    void SetReadCommand(const vector<shared_ptr<CommandInfo>> &commands);

    void AddReadCommand(const shared_ptr<CommandInfo> &command);

    void AddWriteCommand(const shared_ptr<CommandInfo> &command);

    shared_ptr<CommandInfo> GetWriteCommand(const string &spot_id);

    bool IsCollect();

    void Collect();

    void DebugCollect();

    bool IsDebug();

    void SetCollectStatus(bool is_collect);

    void SetCollectLimit(int limit);

    bool NeedLog();

    void LogCommand(const shared_ptr<CommandLogInfo> &info);

    void LogCommand(const shared_ptr<CommandLogInfo> &info, const std::vector<shared_ptr<xbrother::publisher::ISpotInfo>> &spots);

    int Control(const string &resourceID, const string &value);

    int Debug(const string &debug_id, std::vector<shared_ptr<CommandLogInfo>> &logs);

    int Test(list<shared_ptr<BoardTestResult>> &res);

    int PacketCapture(const string &params, string &res);

    int SetDebug(const string &params);

public:
    void destroyLogger();

private:
    shared_ptr<BoardInfo> info_;
    shared_ptr<BoardStatus> status_;

    bool push_stop_collect_;
    unsigned char debug_count_;
    int stop_collect_push_count_;
    int64_t collect_count_;
    int64_t debug_timestamp_;
    int64_t start_collect_timestamp_;

    PacketCaptureLogger *packet_capture_;
    mutex *lock_;
    mutex debug_lock_;
    shared_ptr<ICommandLogger> debug_logger_;

    list<shared_ptr<Spot>> read_spots_;
    list<shared_ptr<Spot>> write_spots_;

    shared_ptr<xbrother::binary_driver::Protocol> protocol_;

    list<shared_ptr<CommandInfo>> read_commands_;
    list<shared_ptr<CommandInfo>> write_commands_;

    unordered_map<int, bool> debug_command_;
    bool can_publish_;
};