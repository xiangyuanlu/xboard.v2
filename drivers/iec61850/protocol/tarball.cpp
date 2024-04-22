#include "tarball.h"

#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#define LOCALNS lindenb::io
#define TARHEADER static_cast<PosixTarHeader*>(header)

void LOCALNS::init(void* header) {
  std::memset(header, 0, sizeof(PosixTarHeader));
  std::strncpy(TARHEADER->magic, "ustar", sizeof(TARHEADER->magic) - 1);  // NOSONAR
  std::strncpy(TARHEADER->version, " ", sizeof(TARHEADER->version) - 1);  // NOSONAR
  std::snprintf(TARHEADER->mtime, sizeof(TARHEADER->mtime), "%011lo", time(NULL));
  std::snprintf(TARHEADER->mode, sizeof(TARHEADER->mode), "%07o", 0644);
  std::snprintf(TARHEADER->gname, sizeof(TARHEADER->gname), "%s", "users");
}

void LOCALNS::checksum(void* header) {
  unsigned int sum = 0;
  char* p = (char*)header;
  char* q = p + sizeof(PosixTarHeader);
  while (p < TARHEADER->checksum) sum += *p++ & 0xff;
  for (int i = 0; i < 8; ++i) {
    sum += ' ';
    ++p;
  }
  while (p < q) sum += *p++ & 0xff;

  std::snprintf(TARHEADER->checksum, sizeof(TARHEADER->checksum), "%06o", sum);
}

void LOCALNS::size(void* header, unsigned long fileSize) { std::snprintf(TARHEADER->size, sizeof(TARHEADER->size), "%011llo", (long long unsigned int)fileSize); }

void LOCALNS::filename(void* header, const char* filename) {
  if (filename == nullptr)
    return;
  char temDest[1024];
  std::strncpy(temDest, filename, sizeof(temDest) - 1);  // NOSONAR
  temDest[sizeof(temDest) - 1] = 0;
  if (filename == NULL || filename[0] == 0 ||
      std::strlen(temDest) >= 100) {  // NOSONAR
    std::cout << "invalid archive name \"" << filename << "\"";
  }
  std::snprintf(TARHEADER->name, 100, "%s", filename);
}

void LOCALNS::Tar::_init(void* header) {
  std::memset(header, 0, sizeof(PosixTarHeader));
  std::strncpy(TARHEADER->magic, "ustar", sizeof(TARHEADER->magic) - 1);  // NOSONAR
  std::strncpy(TARHEADER->version, " ", sizeof(TARHEADER->version) - 1);  // NOSONAR
  std::snprintf(TARHEADER->mtime, sizeof(TARHEADER->mtime), "%011lo", time(NULL));
  std::snprintf(TARHEADER->mode, sizeof(TARHEADER->mode), "%07o", 0644);
  std::snprintf(TARHEADER->gname, sizeof(TARHEADER->gname), "%s", "users");
}

void LOCALNS::Tar::_checksum(void* header) {
  unsigned int sum = 0;
  char* p = (char*)header;
  char* q = p + sizeof(PosixTarHeader);
  while (p < TARHEADER->checksum) sum += *p++ & 0xff;
  for (int i = 0; i < 8; ++i) {
    sum += ' ';
    ++p;
  }
  while (p < q) sum += *p++ & 0xff;

  std::snprintf(TARHEADER->checksum, sizeof(TARHEADER->checksum), "%06o", sum);
}

void LOCALNS::Tar::_size(void* header, unsigned long fileSize) { std::snprintf(TARHEADER->size, sizeof(TARHEADER->size), "%011llo", (long long unsigned int)fileSize); }

void LOCALNS::Tar::_filename(void* header, const char* filename) {
  if (filename == nullptr) {
    return;
  }
  char temDest[1024];
  std::strncpy(temDest, filename, sizeof(temDest) - 1);  // NOSONAR
  temDest[sizeof(temDest) - 1] = 0;
  if (filename == NULL || filename[0] == 0 ||
      std::strlen(temDest) >= 100) {  // NOSONAR
    std::cout << "invalid archive name \"" << filename << "\"";
  }
  std::snprintf(TARHEADER->name, 100, "%s", filename);
}

void LOCALNS::Tar::_endRecord(std::size_t len) {
  char c = '\0';
  while ((len % sizeof(PosixTarHeader)) != 0) {
    out.write(&c, sizeof(char));
    ++len;
  }
}

LOCALNS::Tar::Tar(std::ostream& out) : _finished(false), out(out) {}

LOCALNS::Tar::~Tar() {}

/** writes 2 empty blocks. Should be always called before closing the Tar file */
void LOCALNS::Tar::finish() {
  _finished = true;
  // The end of the archive is indicated by two blocks filled with binary zeros
  PosixTarHeader header;
  std::memset((void*)&header, 0, sizeof(PosixTarHeader));
  out.write((const char*)&header, sizeof(PosixTarHeader));
  out.write((const char*)&header, sizeof(PosixTarHeader));
  out.flush();
}

void LOCALNS::Tar::put(const char* filename, const std::string& s) { put(filename, s.c_str(), s.size()); }
void LOCALNS::Tar::put(const char* filename, const char* content) {
  if (content == nullptr) {
    return;
  }
  char temDest[1024];
  std::strncpy(temDest, content, sizeof(temDest) - 1);  // NOSONAR
  temDest[sizeof(temDest) - 1] = 0;
  put(filename, content, std::strlen(temDest));  // NOSONAR
}

void LOCALNS::Tar::put(const char* filename, const char* content, std::size_t len) {
  PosixTarHeader header;
  _init((void*)&header);
  _filename((void*)&header, filename);
  header.typeflag[0] = 0;
  _size((void*)&header, len);
  _checksum((void*)&header);
  out.write((const char*)&header, sizeof(PosixTarHeader));
  out.write(content, len);
  _endRecord(len);
}

void LOCALNS::Tar::putFile(const char* filename, const char* nameInArchive) {
  char buff[BUFSIZ];
  std::FILE* in = std::fopen(filename, "rb");
  if (in == NULL) {
    std::cout << "Cannot open " << filename << " " << std::strerror(errno);
  }
  std::fseek(in, 0L, SEEK_END);
  long int len = std::ftell(in);
  std::fseek(in, 0L, SEEK_SET);

  PosixTarHeader header;
  _init((void*)&header);
  _filename((void*)&header, nameInArchive);
  header.typeflag[0] = 0;
  _size((void*)&header, len);
  _checksum((void*)&header);
  out.write((const char*)&header, sizeof(PosixTarHeader));

  std::size_t nRead = 0;
  while ((nRead = std::fread(buff, sizeof(char), BUFSIZ, in)) > 0) {
    out.write(buff, nRead);
  }
  std::fclose(in);

  _endRecord(len);
}