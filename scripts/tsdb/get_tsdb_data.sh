#!/bin/sh

echo "/offline_sync?action=get_data&time_begin=2022-03-01%2014:07:00&time_end=-1&oid=0_101_1,0_110_5"
curl -X GET "http://127.0.0.1:6100/offline_sync?action=get_data&time_begin=2022-03-01%2014:07:00&time_end=-1&oid=0_101_1,0_110_5"

