#!/bin/bash
 
## rootless and user install rootfs ,using patchelf cmd, and would modify bin file
WORKSPACE=$(cd "$(dirname "$0")"; pwd)
echo "xboard exta.sh call"
echo "RUNTIME_ROOTLESS=$RUNTIME_ROOTLESS"
echo "RUNTIME_ROOTFS=$RUNTIME_ROOTFS"
echo "PLATFORM=$PLATFORM"
echo "PROFILE_PATH=$PROFILE_PATH"
echo "LOCAL_HOST=$LOCAL_HOST"
echo "SERVICE_HOSTS=$SERVICE_HOSTS"
echo "WORKSPACE=$WORKSPACE"

##
mkdir -p $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/
mkdir -p $RUNTIME_ROOTFS/opt/xbrother/xboard/

if [ "$PLATFORM" = "arm64" ]; then
    /bin/cp -r  $WORKSPACE/../../lib/linux_arm64/plugins $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/
    /bin/cp -r  $WORKSPACE/../../lib/linux_arm64/libsystem_arm64 $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/
    /bin/cp -r $WORKSPACE/../../etc/config $RUNTIME_ROOTFS/opt/xbrother/xboard/
    # /bin/cp -r $WORKSPACE/../../lib/linux_arm64/plugins $RUNTIME_ROOTFS/opt/xbrother/xboard/
elif [ "$PLATFORM" = "centos" ]; then 
    /bin/cp -r  $WORKSPACE/../../lib/linux_amd64/plugins $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/
    /bin/cp -r  $WORKSPACE/../../lib/linux_amd64/libsystem_centos $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/
    /bin/cp -r $WORKSPACE/../../etc/config $RUNTIME_ROOTFS/opt/xbrother/xboard/
    # /bin/cp -r $WORKSPACE/../../lib/linux_amd64/plugins $RUNTIME_ROOTFS/opt/xbrother/xboard/
else
    /bin/cp -r  $WORKSPACE/../../lib/linux_arm32/plugins $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/
    /bin/cp -r  $WORKSPACE/../../lib/linux_arm32/libsystem_embedded $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/
    /bin/cp -r $WORKSPACE/../../etc/config $RUNTIME_ROOTFS/opt/xbrother/xboard/
    # /bin/cp -r $WORKSPACE/../../lib/linux_arm32/plugins $RUNTIME_ROOTFS/opt/xbrother/xboard/
fi


if [ $RUNTIME_ROOTLESS ]; then
    if [ "$RUNTIME_ROOTLESS" = "true" ]; then
        if [ "$PLATFORM" = "arm64" ]; then
            patchelf --set-interpreter $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/libsystem_arm64/ld-linux-aarch64.so.1  $WORKSPACE/../../bin/xboard.v2
            patchelf --set-rpath $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/libsystem_arm64 $WORKSPACE/../../bin/xboard.v2
        elif [ "$PLATFORM" = "centos" ]; then 
            patchelf --set-interpreter $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/libsystem_centos/ld-linux-x86-64.so.2  $WORKSPACE/../../bin/xboard.v2
            patchelf --set-rpath $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/libsystem_centos $WORKSPACE/../../bin/xboard.v2
        else
            patchelf --set-interpreter $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/libsystem_embedded/ld-linux-armhf.so.3  $WORKSPACE/../../bin/xboard.v2
            patchelf --set-rpath $RUNTIME_ROOTFS/opt/data/glusterfsdata/mount/xboard/libsystem_embedded $WORKSPACE/../../bin/xboard.v2
        fi
    fi
fi


##Server Node
if [ "$PROFILE_PATH" ] && [ "$PROFILE_PATH" != " " ]; then
  echo "source $PROFILE_PATH"
  LOCAL_HOST=$(source "$PROFILE_PATH"; echo $LOCAL_HOST)
  echo "LOCAL_HOST=$LOCAL_HOST"
fi

if [ "$SERVICE_HOSTS" ] && [ "$LOCAL_HOST" ]; then
  node_index=$(echo "$SERVICE_HOSTS" | grep -bo "$LOCAL_HOST" | cut -d: -f1)

  if [ "$node_index" ] && [ "$node_index" -gt 1 ]; then
    substring=$(echo "$SERVICE_HOSTS" | cut -c1-"$node_index")
    server_node=$(echo "$substring" | grep -o ',' | wc -l)

    sed -i 's#@INSTALL_SERVER_NODE@#'"$server_node"'#g' $WORKSPACE/../../config/env.json
  fi
fi

sed -i 's#@INSTALL_SERVER_NODE@#0#g' $WORKSPACE/../../config/env.json