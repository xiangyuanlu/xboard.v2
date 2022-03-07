#!/bin/sh

echo "/strategy/add"
curl -X POST -d '{
"name":"test_strategy",
"groups": [
{
	"conditions": [
	{
		"type": "value",
		"key": "0_101_1_1_0",
		"operator": "==",
		"value": "123",
		"rel_operator": "&&"
	}
	],
	"operator": "&&"
}
],
"action": {
	"type": "value",
	"key": "0_101_X",
	"operator": "=",
	"value": "20"
}
}' "http://127.0.0.1:6100/strategy/add" 

echo
echo

echo "/strategy/update"
curl -X POST -d '{
"name":"test_strategy",
"groups": [
{
	"conditions": [
	{
		"type": "value",
		"key": "0_101_1_1_0",
		"operator": "==",
		"value": "123",
		"rel_operator": "&&"
	}
	],
	"operator": "&&"
}
],
"action": {
	"type": "value",
	"key": "0_101_X",
	"operator": "=",
	"value": "20"
},
"last_name": "test_strategy"
}' "http://127.0.0.1:6100/strategy/update" 

