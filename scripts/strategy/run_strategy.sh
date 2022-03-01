#!/bin/sh

echo "/strategy/run"
curl -X POST -d '{
"name": "test_strategy",
}' "http://127.0.0.1:6100/strategy/run"


