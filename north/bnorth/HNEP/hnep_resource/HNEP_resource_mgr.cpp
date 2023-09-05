#include "HNEP_resource_mgr.h"

#include "HNEP_context.h"
#include "HNEP_util.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

bool HNEPIDAccessor::LoadIndex(const std::unordered_map<std::string, int>& header2index) {
  auto thirdDidIndexIt = header2index.find(IDLabel::THIRD_DID);
  auto resourceIDIndexIt = header2index.find(IDLabel::RESOURCE_ID);
  auto signalIDIndexIt = header2index.find(AttributeLabel::SignalID);
  auto signalNumberIndexIt = header2index.find(AttributeLabel::SignalNumber);
  if (thirdDidIndexIt == header2index.end() || resourceIDIndexIt == header2index.end() ||
      signalIDIndexIt == header2index.end() || signalNumberIndexIt == header2index.end())
    return false;

  m_ResourceIDIndex = resourceIDIndexIt->second;
  m_ThirdDidIndex = thirdDidIndexIt->second;
  m_SignalIDIndex = signalIDIndexIt->second;
  m_SignalNumberIndex = signalNumberIndexIt->second;

  return true;
}

bool HNEPIDAccessor::LoadRow(const std::vector<std::string>& rowData) {
  m_resourceID = rowData[m_ResourceIDIndex];
  m_thirdDid = rowData[m_ThirdDidIndex];
  m_SPID = hnep_util::CombineID(rowData[m_SignalIDIndex], rowData[m_SignalNumberIndex]);
  return true;
}

HNEPResourceMgr::HNEPResourceMgr() : m_context(nullptr) { m_IDAccessor = std::make_shared<HNEPIDAccessor>(); }

bool HNEPResourceMgr::Init(HNEPContext* context) {
  if (nullptr == context->cfg || nullptr == context->spotCache) return false;
  m_context = context;
  auto indexPath = context->cfg->commonConf.BNorthHome + context->cfg->commonConf.fileConf.indexConfig;
  if (!ResourceMgr::Init(indexPath, context->spotCache)) {
    Error("bnorth: resource index config failed, source file:{}", indexPath);
    return false;
  }
  if (!m_hnepIndexer.Load(m_sourceIndex.indexs)) return false;
  m_resourceContext.RegisterParseNotic("HNEPResource",
                                       std::bind(&HNEPResourceMgr::ParseResource, this, std::placeholders::_1));
  m_resourceContext.RegisterClearNotic("HNEPResource", std::bind(&HNEPResourceMgr::Clear, this));
  m_resourceContext.RegisterFinishNotice("HNEPResource",
                                         std::bind(&HNEPResourceMgr::OnResourceReplaced, this, std::placeholders::_1));
  return true;
}

void HNEPResourceMgr::Clear() { ResourceHandler<SpotAttr, DeviceAttr>::Clear(); }

void HNEPResourceMgr::SaveFile() {
  ResourceMgr::SaveFile();
  SaveDevConfFile();
}

//存储所有资源信息到devices_FSUID.xml中
void HNEPResourceMgr::SaveDevConfFile() {
  SendDevConfDataInfo allDevConfDataInfo;
  GetAllResource(allDevConfDataInfo);
  SaveDevConfFile(allDevConfDataInfo.Values);
}

void HNEPResourceMgr::Row2TargetDevice(const std::vector<std::string>& rowData, DeviceAttr& deviceData) {
  deviceData.DeviceName = rowData[m_hnepIndexer.DeviceName()];
  deviceData.DeviceType = rowData[m_hnepIndexer.DeviceType()];
  deviceData.DeviceSubType = rowData[m_hnepIndexer.DeviceSubType()];
  deviceData.Model = rowData[m_hnepIndexer.Model()];
  deviceData.Brand = rowData[m_hnepIndexer.Brand()];
  deviceData.RatedCapacity = atof(rowData[m_hnepIndexer.RatedCapacity()].c_str());
  deviceData.Version = rowData[m_hnepIndexer.Version()];
  deviceData.BeginRunTime = rowData[m_hnepIndexer.BeginRunTime()];
  deviceData.DevDescribe = rowData[m_hnepIndexer.DevDescribe()];
  deviceData.ConfRemark = rowData[m_hnepIndexer.ConfRemark()];
}

void HNEPResourceMgr::Row2TargetSpot(const std::vector<std::string>& rowData, SpotAttr& spotData) {
  spotData.SignalID = rowData[m_hnepIndexer.SignalID()];
  spotData.SignalNumber = rowData[m_hnepIndexer.SignalNumber()];
  spotData.SignalName = rowData[m_hnepIndexer.SignalName()];
  spotData.SPType = EnumType(atoi(rowData[m_hnepIndexer.SPType()].c_str()));
  spotData.SPTypeName = rowData[m_hnepIndexer.SPTypeName()];
  spotData.NMAlarmID = rowData[m_hnepIndexer.NMAlarmID()];
  spotData.Operator = rowData[m_hnepIndexer.Operator()];
  spotData.AlarmLevel = EnumLevel(atoi(rowData[m_hnepIndexer.AlarmLevel()].c_str()));
  spotData.AlarmThreshold = atof(rowData[m_hnepIndexer.AlarmThreshold()].c_str());
  spotData.StartDelay = atoi(rowData[m_hnepIndexer.StartDelay()].c_str());
  spotData.EndDelay = atoi(rowData[m_hnepIndexer.EndDelay()].c_str());
  spotData.Period = atoi(rowData[m_hnepIndexer.Period()].c_str());
  spotData.AbsoluteVal = atof(rowData[m_hnepIndexer.AbsoluteVal()].c_str());
  spotData.RelativeVal = atof(rowData[m_hnepIndexer.RelativeVal()].c_str());
  spotData.StorageRefTime = rowData[m_hnepIndexer.StorageRefTime()];
}

//当设备属性更新时，传入最新数据通知其他模块(TODO:比较更新效率)
void HNEPResourceMgr::OnDeviceUpdated(const DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& deviceNode) {
  // TODO添加其他回调

  //更新资源表
  std::vector<std::string> rowData(m_sourceIndex.indexSize, "");
  Device2Row(deviceNode.deviceData, rowData);
  //使用部分更新方式
  for (auto& spotIt : deviceNode.spotProxys) {
    //复制一份，避免测点信息覆盖
    auto spotRow = rowData;
    Spot2Row(spotIt.second.spotData.spotMessage, spotRow);
    //每一个测点信息重新写回资源表
    m_resourceContext.SetRow(deviceNode.thirdDid, spotIt.first, spotRow, false);
  }
}

//当测点属性更新时，传入最新数据通知其他模块
void HNEPResourceMgr::OnSpotUpdated(const std::string& thirdDid, const DeviceAttr& deviceAttr,
                                    const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  // TODO添加其他回调

  //更新资源表
  std::vector<std::string> rowData(m_sourceIndex.indexSize, "");
  //使用替换方式,需要将ID写回(TODO:比较直接替换和部分更新的效率)
  rowData[m_hnepIndexer.ThirdDid()] = thirdDid;
  rowData[m_hnepIndexer.ResourceID()] = spotNode.resourceID;
  Device2Row(deviceAttr, rowData);
  Spot2Row(spotNode.spotData.spotMessage, rowData);
  m_resourceContext.SetRow(thirdDid, spotNode.spid, rowData);
}

//重新解析点表结束回调
void HNEPResourceMgr::OnResourceReplaced(size_t count) {
  SendDevConfDataInfo sendDevConfDataInfo;
  sendDevConfDataInfo.SUID = m_context->cfg->localInfoConf.SUID;
  GetAllResource(sendDevConfDataInfo);
  //资源信息更新上报
  for (auto& clientPair : m_context->clientMgr->GetAllClients()) {
    clientPair.second->SendDevConfData(sendDevConfDataInfo);
  }
  //存储资源信息
  //如果还没初始化，不生成资源文件
  if (m_context->cfg->localInfoConf.SUID.empty()) return;
  SaveDevConfFile(sendDevConfDataInfo.Values);
}

//存储指定资源信息到devices_FSUID.xml中
void HNEPResourceMgr::SaveDevConfFile(const TDevConfList& tDevConfList) {
  // TODO更优雅地组织代码
  std::string serialData = xpack102::xml::encode(tDevConfList, "Devices", 0, 2, ' ');
  std::string countAttr = " Count=\"" + to_string(tDevConfList.devices.size()) + '\"';
  std::size_t deviceEndPos = serialData.find("Devices") + 7;
  serialData.insert(deviceEndPos, countAttr);
  serialData.insert(0, MessageDefine::XML_DEFINE);
  std::string fileName = "devices_" + m_context->cfg->localInfoConf.SUID + ".xml";
  auto path = m_context->ftpServerMgr->GetLocalPath() + "/" + HNEPDefine::FTP_CONFIG_DIR;
  util::MakePath(path);
  bnorth_util::SaveString(path + fileName, serialData);
}

//将设备信息写入数组相应位置,避免写入0
void HNEPResourceMgr::Device2Row(const DeviceAttr& deviceData, std::vector<std::string>& rowData) {
  rowData[m_hnepIndexer.DeviceName()] = deviceData.DeviceName;
  rowData[m_hnepIndexer.DeviceType()] = deviceData.DeviceType;
  rowData[m_hnepIndexer.DeviceSubType()] = deviceData.DeviceSubType;
  rowData[m_hnepIndexer.Model()] = deviceData.Model;
  rowData[m_hnepIndexer.Brand()] = deviceData.Brand;
  if (0 != deviceData.RatedCapacity) rowData[m_hnepIndexer.RatedCapacity()] = std::to_string(deviceData.RatedCapacity);
  rowData[m_hnepIndexer.Version()] = deviceData.Version;
  rowData[m_hnepIndexer.BeginRunTime()] = deviceData.BeginRunTime;
  rowData[m_hnepIndexer.DevDescribe()] = deviceData.DevDescribe;
  rowData[m_hnepIndexer.ConfRemark()] = deviceData.ConfRemark;
}

//将测点信息写入数组相应位置,避免写入0
void HNEPResourceMgr::Spot2Row(const SpotAttr& spotData, std::vector<std::string>& rowData) {
  rowData[m_hnepIndexer.SignalID()] = spotData.SignalID;
  rowData[m_hnepIndexer.SignalNumber()] = spotData.SignalNumber;
  rowData[m_hnepIndexer.SignalName()] = spotData.SignalName;
  rowData[m_hnepIndexer.SPType()] = std::to_string(static_cast<int>(spotData.SPType));
  rowData[m_hnepIndexer.SPTypeName()] = spotData.SPTypeName;
  rowData[m_hnepIndexer.NMAlarmID()] = spotData.NMAlarmID;
  // rowData[m_hnepIndexer.MapperValue()] = spotData.MapperValue;
  rowData[m_hnepIndexer.Operator()] = spotData.Operator;
  // rowData[m_hnepIndexer.OptionID()] = std::to_string(static_cast<int>(spotData.OptionID));
  rowData[m_hnepIndexer.AlarmLevel()] = std::to_string(static_cast<int>(spotData.AlarmLevel));
  rowData[m_hnepIndexer.AlarmThreshold()] = std::to_string(spotData.AlarmThreshold);
  if (spotData.StartDelay > 0) rowData[m_hnepIndexer.StartDelay()] = std::to_string(spotData.StartDelay);
  if (spotData.EndDelay > 0) rowData[m_hnepIndexer.EndDelay()] = std::to_string(spotData.EndDelay);
  if (spotData.Period > 0) rowData[m_hnepIndexer.Period()] = std::to_string(spotData.Period);
  if (0 != spotData.AbsoluteVal) rowData[m_hnepIndexer.AbsoluteVal()] = std::to_string(spotData.AbsoluteVal);
  if (0 != spotData.RelativeVal) rowData[m_hnepIndexer.RelativeVal()] = std::to_string(spotData.RelativeVal);
  // rowData[m_hnepIndexer.Hysteresis()] = spotData.Hysteresis;
  rowData[m_hnepIndexer.StorageRefTime()] = spotData.StorageRefTime;
}

}  // namespace xboard
}  // namespace xbrother