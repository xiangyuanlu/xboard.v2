#!/bin/sh

echo "/strategy/enable"
curl -X POST -d '{
"name": "test_strategy",
"enable": false
}' "http://127.0.0.1:6100/strategy/enable"

