// rapidcsv的空行会加载为包含一个空字符串的数组

#include "resource_context.h"

#include <iconv.h>
#include <malloc.h>
#include <unistd.h>

#include "pkg/util/log/log.h"
#include "src/common_util.h"
#include "third_party/uchardet-master/src/uchardet.h"

namespace xbrother {
namespace xboard {

//解析点表，调用各个模块的解析方法
//每次解析,做一次备份
//如果解析失败,尝试恢复
bool ResourceContext::LoadFile(const std::string& path, std::shared_ptr<IDAccessor>& idAccessor) {
  {
    m_doc.Load(path);
    auto rowCount = m_doc.GetRowCount();
    auto columnSize = m_doc.GetColumnNames().size();
    if (rowCount <= 0) return false;
    //通知各模块清理ID引用
    PublishClearNotice();
    decltype(rowCount) loadedCount = 0;
    SpotDataGroup currSpotGroup;
    for (decltype(rowCount) currRow = 0; currRow < rowCount; currRow++) {
      auto cellValues = m_doc.GetRow<std::string>(currRow);
      if (cellValues.size() != columnSize) continue;
      idAccessor->LoadRow(cellValues);

      const std::string& thirdDid = idAccessor->GetThridDid();
      const std::string& spid = idAccessor->GetSPID();
      const std::string& rid = idAccessor->GetResourceID();
      if (thirdDid.empty() || spid.empty() || rid.empty()) continue;

      if (currSpotGroup.thirdDid != thirdDid) {
        //当前读取到一条新设备数据，通知各模块加载上一个设备的一组测点数据
        if (!currSpotGroup.thirdDid.empty()) {
          PublishParseNotice(currSpotGroup);
          //清空测点
          currSpotGroup.spotProxys.clear();
        }
        currSpotGroup.thirdDid = thirdDid;
      }
      SpotProxy<std::vector<std::string>> spotRow(spid, rid, cellValues);
      currSpotGroup.spotProxys.emplace(spid, spotRow);
      m_rowID2index[CombineRowID(thirdDid, spid)] = currRow;
      loadedCount++;
    }
    //通知各模块加载最后一组数据
    PublishParseNotice(currSpotGroup);
    //通知各模块解析结束
    PublishFinishNotice(loadedCount);
    Info("bnorth: load {} spots from total {} row, csv file: {}", loadedCount, rowCount, path);
    BackupFile(path);
  }
  malloc_trim(0);
  return true;
}

std::string ResourceContext::GetFileEncodeType(const std::string& filePath) {
  std::string type;
  int MAX_SIZE = 2048;
  FILE* file = fopen(filePath.c_str(), "rt");
  if (!file) {
    Info("Failed to open file {}", filePath);
    return NULL;
  }

  uchardet_t ud = uchardet_new();
  if (!ud) {
    Error("Failed to create uchardet handle {}", filePath);
    fclose(file);
    return NULL;
  }

  char buffer[MAX_SIZE];
  size_t bytesRead;
  while ((bytesRead = fread(buffer, 1, MAX_SIZE, file)) > 0) {
    if (uchardet_handle_data(ud, buffer, bytesRead) != 0) {
      Error("Failed to handle data");
      fclose(file);
      uchardet_delete(ud);
      return NULL;
    }
  }

  uchardet_data_end(ud);
  const char* encoding = uchardet_get_charset(ud);
  if (!encoding) {
    // fprintf(stderr, "Failed to detect encoding\n");
    Error("Failed to detect encoding");
    fclose(file);
    uchardet_delete(ud);
    return NULL;
  }

  type = std::string(encoding);
  fclose(file);
  uchardet_delete(ud);
  printf("detectFileEncoding:%s\n", type.c_str());
  return type;
}

bool ResourceContext::Convert2UTF8(const std::string& filePath, const std::string& encode) {
  Info("{} src file encode = {} , need to convert to utf8", filePath, encode);

  FILE* file = fopen(filePath.c_str(), "r");
  if (!file) {
    // fprintf(stderr, "Failed to open file for reading\n");
    Error("Failed to open file for reading");
    return false;
  }

  FILE* tempFile = tmpfile();
  if (!tempFile) {
    // fprintf(stderr, "Failed to create temporary file\n");
    Error("Failed to create temporary file");
    fclose(file);
    return false;
  }

  iconv_t cd = iconv_open("UTF-8", encode.c_str());
  if (cd == (iconv_t)-1) {
    // fprintf(stderr, "Failed to create iconv conversion descriptor\n");
    Error("Failed to create iconv conversion descriptor");
    fclose(file);
    fclose(tempFile);
    return false;
  }

  char buffer[4096];
  size_t bytesRead;
  while ((bytesRead = fread(buffer, 1, sizeof(buffer), file)) > 0) {
    char* inbuf = buffer;
    size_t inbytesleft = bytesRead;
    char outbuf[4096];  // Assuming output buffer size

    char* outptr = outbuf;
    size_t outbytesleft = sizeof(outbuf);

    if (iconv(cd, &inbuf, &inbytesleft, &outptr, &outbytesleft) == (size_t)-1) {
      // fprintf(stderr, "Failed to convert: %d\n", errno);
      // fprintf(stderr, "Failed to convert\n");
      Error("Failed to convert. errNo = {}", errno);
      iconv_close(cd);
      fclose(file);
      fclose(tempFile);
      return false;
    }

    fwrite(outbuf, sizeof(char), sizeof(outbuf) - outbytesleft, tempFile);
  }

  iconv_close(cd);
  fclose(file);

  fseek(tempFile, 0, SEEK_SET);

  file = fopen(filePath.c_str(), "wb");
  if (!file) {
    // fprintf(stderr, "Failed to reopen file for writing\n");
    Error("Failed to reopen file for writing");
    fclose(tempFile);
    return false;
  }

  while ((bytesRead = fread(buffer, 1, sizeof(buffer), tempFile)) > 0) {
    fwrite(buffer, 1, bytesRead, file);
  }

  fclose(tempFile);
  fclose(file);

  printf("file is now UTF-8 encoded.\n");
  Info("file is now UTF-8 encoded.");
  return true;
}

/**
 * @brief 校验配置表,去除ID前后空格和空行
 * 表头必须是配置的表头，每行要么为空，要么rowsize与表头相同
 *
 * @param path 文件绝对路径
 * @param sub2name 表头索引
 * @param errorMsg 校验结果
 * @return bool
 */
bool ResourceContext::CheckFile(const std::string& path, const std::unordered_map<int, std::string>& sub2name,
                                std::string& errorMsg) {
  auto type = GetFileEncodeType(path);
  if (type != "UTF-8") {
    Convert2UTF8(path, type);
  }
  rapidcsv::Document tempDoc(path);
  auto colNames = tempDoc.GetColumnNames();
  int rowSize = colNames.size();
  //以配置的索引文件为准
  for (const auto& [sub, labelName] : sub2name) {
    if (sub < rowSize && labelName != colNames[sub]) {
      errorMsg = "第" + std::to_string(sub + 1) + "列:" + colNames[sub] + " 应为:" + labelName;
      return false;
    }
  }
  for (size_t i = 0, n = tempDoc.GetRowCount(); i < n; ++i) {
    auto rowDatas = tempDoc.GetRow<std::string>(i);
    int currSize = rowDatas.size();
    if (currSize > 1 && currSize != rowSize) {
      errorMsg = "第" + std::to_string(i + 1) + "行数据异常";
      return false;
    }
    for (auto& rowData : rowDatas) {
      rowData = bnorth_util::Trim(rowData);
    }
    tempDoc.SetRow(i, rowDatas);
  }
  tempDoc.Save();
  return true;
}

//清理缓存和文件
void ResourceContext::Clear() {
  PublishClearNotice();
  m_doc.Clear();
}

//删除文件
void ResourceContext::Release() {
  //所有模块均会调用Release方法，无需发布清理通知
  m_doc.Clear();
  //删除备份文件
  if (access(m_backupPath.c_str(), F_OK) == F_OK) unlink(m_backupPath.c_str());
}

//修改或新增一行
void ResourceContext::SetRow(const std::string& thridDid, const std::string& spid,
                             const std::vector<std::string>& rowValues, bool replace) {
  auto rowID = CombineRowID(thridDid, spid);
  auto indexIt = m_rowID2index.find(rowID);
  //新增
  if (indexIt == m_rowID2index.end()) {
    m_doc.InsertRow(m_doc.GetRowCount(), rowValues);
    return;
  }
  //直接替换一行
  if (replace) {
    m_doc.SetRow(indexIt->second, rowValues);
    return;
  }
  //替换部分
  auto oldValues = m_doc.GetRow<std::string>(indexIt->second);
  if (oldValues.size() != rowValues.size()) {
    auto dumpValue = bnorth_util::ContainerDump(oldValues);
    Error("bnorth: SetRow failed, irregular data: ", dumpValue);
    return;
  }
  for (int i = 0, n = oldValues.size(); i < n; ++i) {
    const auto& newValue = rowValues[i];
    if (newValue.empty()) continue;
    oldValues[i] = newValue;
  }
  m_doc.SetRow(indexIt->second, oldValues);
}

//成功保存的文件,做一个备份
void ResourceContext::BackupFile(const std::string& path) {
  m_backupPath = path + ".backup";
  std::string cmd = "cp " + path + " " + m_backupPath;
  OpDebug("bnorth: execute backup file command: {}", cmd);
  putenv("LD_LIBRARY_PATH=/lib");
  system(cmd.c_str());
  putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
}

bool ResourceContext::RecoverFile(const std::string& path) {
  if (m_backupPath.empty() || access(m_backupPath.c_str(), F_OK) != F_OK) return false;
  std::string cmd = "mv " + m_backupPath + " " + path;
  m_backupPath.clear();
  Info("bnorth: execute recover file command: {}", cmd);
  putenv("LD_LIBRARY_PATH=/lib");
  if (system(cmd.c_str()) != 0) {
    Error("bnorth: executed recover buckup file command: {} failed", cmd);
  }
  putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
  return true;
}

void ResourceContext::PublishParseNotice(const SpotDataGroup& dataGroup) {
  auto funcIt = m_name2loadFunc.begin();
  while (funcIt != m_name2loadFunc.end()) {
    if (funcIt->second) {
      funcIt->second(dataGroup);
      ++funcIt;
      continue;
    }
    //删除无效订阅函数
    funcIt = m_name2loadFunc.erase(funcIt);
  }
}

void ResourceContext::PublishClearNotice() {
  auto funcIt = m_name2clearFunc.begin();
  while (funcIt != m_name2clearFunc.end()) {
    if (funcIt->second) {
      funcIt->second();
      ++funcIt;
      continue;
    }
    //删除无效订阅函数
    funcIt = m_name2clearFunc.erase(funcIt);
  }
}

void ResourceContext::PublishFinishNotice(size_t count) {
  auto funcIt = m_name2finishFunc.begin();
  while (funcIt != m_name2finishFunc.end()) {
    if (funcIt->second) {
      funcIt->second(count);
      ++funcIt;
      continue;
    }
    //删除无效订阅函数
    funcIt = m_name2finishFunc.erase(funcIt);
  }
}

void ResourceContext::RegisterClearNotic(const std::string& name, ClearCallback callback) {
  if (callback) m_name2clearFunc[name] = callback;
}

void ResourceContext::RegisterParseNotic(const std::string& name, ParseCallback callback) {
  if (callback) m_name2loadFunc[name] = callback;
}

void ResourceContext::RegisterFinishNotice(const std::string& name, FinishCallback callback) {
  if (callback) m_name2finishFunc[name] = callback;
}

void ResourceContext::Degister(const std::string& name, int unusedType) {
  if ((unusedType & ContextNoticeType::Clear) == ContextNoticeType::Clear) {
    m_name2clearFunc.erase(name);
  }
  if ((unusedType & ContextNoticeType::Parse) == ContextNoticeType::Parse) {
    m_name2loadFunc.erase(name);
  }
  if ((unusedType & ContextNoticeType::Finish) == ContextNoticeType::Finish) {
    m_name2finishFunc.erase(name);
  }
}

}  // namespace xboard
}  // namespace xbrother