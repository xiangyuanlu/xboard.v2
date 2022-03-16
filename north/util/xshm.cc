#include "xshm.h"
#include "shm_implement.h"

std::map<string, IShm *> m_mapNameToShm;

bool containsShm(const string &name) {
    if (m_mapNameToShm.find(name) != m_mapNameToShm.end()) {
        return true;
    }
    return false;
}

IShm *GetShm(const string &name) {
    if (containsShm(name)) {
        if (m_mapNameToShm[name] != nullptr) {
            return m_mapNameToShm[name];
        }
    }
    IShm *pShm = new ShareMemory(name);
    m_mapNameToShm[name] = pShm;
    return pShm;
}

void DestroyShm(const string &name) {
    IShm *pShm = m_mapNameToShm[name];
    delete pShm;
    m_mapNameToShm[name] = nullptr;
}


