class Command
{
public:
    Command();
    virtual ~Command();
    const std::vector<Spot> &GetSpot();

    virtual int GetRequest(uint8_t *req, int size) const;

    virtual int Wait(uint8_t *msg, int timeout);
    int ID();
    int Reset();

    void AddSpot(Spot mm);
    virtual int Respose(uint8_t *msg, int size);

private:
    int id;
    bool write_flag;
    std::vector<shared_ptr<Spot>> spots;
    
};

class FlowCtr
{
public:
    /**
    数据采集：与设备交互，并实现测点数据解析
    @param  [in] board 板卡信息
    @return  成功SUCCESS_X 失败 参考 lib/types/error_code.h
    @remark  备注
    */
    virtual int Collect(Board &board) = 0;

    /**
    下发控制：实现修改设备控制测点值到

    @param  [in] board 板卡信息
    @param  [in] value 设置的值，由用户输入
    @return  成功SUCCESS_X 失败 参考 lib/types/error_code.h
    @remark  备注
    */
    virtual int Control(Board &board, const string &value) = 0;
};

