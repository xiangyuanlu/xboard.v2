#pragma once

//实现mkdir -p
int createDir(const char *new_path, int perms);

//实现rm -rf
int deleteDir(const char *dirName);
