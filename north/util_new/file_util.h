#ifndef FILE_UTIL_H
#define FILE_UTIL_H
#include <string.h>

#include <string>
#include <vector>
using std::string;

//�ж��ļ��л����ļ��Ƿ���Է���
bool CanAccess(const string &dir);
//�����ļ��У�֧�ֵݹ�·�����������򷵻�true
bool mkdir(const string &dirPath);
//��ȡ�ļ���С
int GetFileSize(const string &filepath);
//��ȡ�ļ�����
bool ReadFile(const string &filepath, string &buf);
//д���ļ�
bool WriteFile(const string &filepath, const string &content);

void RemoveFile(const string &filepath);
//�г�һ��Ŀ¼�µ������ļ�
void ScanDir(const char *dirname, std::vector<string> &files);

#endif