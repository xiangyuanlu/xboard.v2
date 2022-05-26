# Install script for directory: /home/xbrother/code/xboard.v2/third_party/openssl-1.1.1k

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "/usr/local")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Install shared libraries without execute permission?
if(NOT DEFINED CMAKE_INSTALL_SO_NO_EXE)
  set(CMAKE_INSTALL_SO_NO_EXE "1")
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/openssl" TYPE FILE FILES
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/aes.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/asn1.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/asn1err.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/asn1t.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/async.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/asyncerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/bio.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/bioerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/blowfish.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/bn.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/bnerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/buffer.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/buffererr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/camellia.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/cast.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/cmac.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/cms.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/cmserr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/comp.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/comperr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/conf.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/conf_api.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/conferr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/crypto.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/cryptoerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ct.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/cterr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/des.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/dh.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/dherr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/dsa.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/dsaerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/dtls1.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/e_os2.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ebcdic.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ec.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ecdh.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ecdsa.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ecerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/engine.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/engineerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/err.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/evp.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/evperr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/hmac.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/idea.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/kdf.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/kdferr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/lhash.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/md2.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/md4.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/md5.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/mdc2.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/modes.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/obj_mac.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/objects.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/objectserr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ocsp.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ocsperr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/opensslconf.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/opensslv.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ossl_typ.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/pem.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/pem2.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/pemerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/pkcs12.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/pkcs12err.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/pkcs7.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/pkcs7err.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/rand.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/rand_drbg.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/randerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/rc2.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/rc4.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/rc5.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ripemd.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/rsa.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/rsaerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/safestack.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/seed.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/sha.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/srp.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/srtp.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ssl.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ssl2.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ssl3.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/sslerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/stack.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/store.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/storeerr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/symhacks.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/tls1.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ts.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/tserr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/txt_db.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/ui.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/uierr.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/whrlpool.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/x509.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/x509_vfy.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/x509err.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/x509v3.h"
    "/home/xbrother/code/xboard.v2/build/_deps/openssl-build/include/openssl/x509v3err.h"
    )
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/openssl" TYPE FILE FILES
    "/home/xbrother/code/xboard.v2/third_party/openssl-1.1.1k/FAQ"
    "/home/xbrother/code/xboard.v2/third_party/openssl-1.1.1k/LICENSE"
    "/home/xbrother/code/xboard.v2/third_party/openssl-1.1.1k/README"
    "/home/xbrother/code/xboard.v2/third_party/openssl-1.1.1k/README.ENGINE"
    )
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share" TYPE DIRECTORY FILES "/home/xbrother/code/xboard.v2/third_party/openssl-1.1.1k/doc")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for each subdirectory.
  include("/home/xbrother/code/xboard.v2/build/_deps/openssl-build/crypto/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/openssl-build/ssl/cmake_install.cmake")

endif()

