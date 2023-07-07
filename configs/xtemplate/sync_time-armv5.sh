#!/bin/sh

NTP_SERVER=
LAST_UPDATE=
UPDATE_STATUS=-1
AUTO_UPDATE=0
/usr/bin/ntpdate -b -u 3883 $NTP_SERVER && hwclock -uw
