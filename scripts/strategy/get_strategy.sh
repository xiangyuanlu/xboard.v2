#!/bin/sh

echo "/strategy/list?number=1&size=10"
curl -X GET "http://127.0.0.1:6100/strategy/list?number=1&size=10"

echo
echo

echo "/strategy/info?name=test_strategy"
curl -X GET "http://127.0.0.1:6100/strategy/info?name=test_strategy"
