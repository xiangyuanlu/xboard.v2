#!/bin/sh

echo "/xtsdb/set"
curl -X POST -d '{
"period": 60,
"storage_time": 30,
"storage_switch": 1
}' "http://127.0.0.1:6100/xtsdb/set"

