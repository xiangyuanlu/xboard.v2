#!/bin/sh

NTP_SERVER=
LAST_UPDATE=
UPDATE_STATUS=0
AUTO_UPDATE=0
/usr/bin/ntpdate -b -n 3883 $NTP_SERVER && hwclock -uw
