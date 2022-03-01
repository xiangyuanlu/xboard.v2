#!/bin/sh

curl -X POST -d '{
"ID":"test_northor_id",
"payload":{
	"guid":"7a86f23c61cbd751c6c288b85970e3d3",
	"id":"hah",
	"name":"test_northor_name",
	"target":"127.0.0.2",
	"breakPoint":1,
	"continueTime":5,
	"timingPush":1,
	"pushInterval":5,
	"protocol":"test"
}
}' "http://127.0.0.1:6100/api/v2/configs/xbroker/xnorth"

