curl -X POST -d '{
    "devices": [
        {
            "device_type": "2.5.14.1.1.1.3",
            "name": "3号温湿度设备",
            "device_id": "3号温湿度设备",
            "protocol": "protocol=modbusRTU;addr=1",
            "transfer": "transfer=TcpTransfer;ip=192.168.33.207;port=21001;timeout=5000",
            "limit_interval": 1000,
            "status_rule": "status_rule=1;param=5"
        }
    ]
}' "http://127.0.0.1/api/v3/project/device/new"