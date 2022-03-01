#!/bin/sh

echo "/strategy/delete"
curl -X POST -d '{
"names": [
	"test_strategy"
]
}' "http://127.0.0.1:6100/strategy/delete"

