#!/bin/sh

NTP_SERVER=
LAST_UPDATE=
UPDATE_STATUS=0
AUTO_UPDATE=0
ntpdate -b $NTP_SERVER && hwclock -uw
