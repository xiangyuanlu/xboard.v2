#!/bin/sh
set -e
echo "=== list collect threads ==="
docker exec e2e-xboard sh -c '
for t in /proc/1/task/*; do
  name=$(cat $t/comm 2>/dev/null)
  if [ "$name" = "collect" ]; then
    tid=$(basename $t)
    state=$(awk "/^State:/ { print \$2, \$3 }" $t/status 2>/dev/null)
    wchan=$(cat $t/wchan 2>/dev/null)
    echo "tid=$tid name=$name state=$state wchan=$wchan"
    echo "--- stack ---"
    cat $t/stack 2>/dev/null | head -20
    echo
  fi
done'
echo "=== all /proc/net/tcp entries ==="
docker exec e2e-xboard sh -c 'cat /proc/net/tcp /proc/net/tcp6 2>/dev/null | grep -v "uid   timeout" | awk "{ print \$2, \$3, \$4 }"'
