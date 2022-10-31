-- SELECT * FROM sqlite_master
-- SELECT * FROM tsdb
-- DELETE FROM north WHERE id = "54400f332173c195c64d2a098a288315";
SELECT * FROM north;
-- update north set option = "{\"guid\":\"54400f332173c195c64d2a098a288315\",\"id\":\"54400f332173c195c64d2a098a288315\",\"name\":\"55.242_snmp_north\",\"breakPoint\":0,\"continueTime\":3,\"timingPush\":0,\"pushInterval\":15,\"protocol\":\"snmpV1\",\"option\":\"{\\"port\\":1610,\\"oidRule\\":1,\\"readCommunityKey\\":\\"public\\",\\"writeCommunityKey\\":\\"private\\"}\"}" where id = "54400f332173c195c64d2a098a288315";