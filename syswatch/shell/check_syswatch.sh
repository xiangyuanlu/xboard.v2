#!/bin/sh

SYSWATCH_BIN=/xbrother/app/syswatch/syswatch
SYSWATCH_CONF=/xbrother/app/syswatch/config.ini

is_syswatch_running()
{
	for comm in /proc/[0-9]*/comm
	do
		[ -r "$comm" ] || continue
		read name < "$comm" || continue
		[ "$name" = "syswatch" ] && return 0
	done
	return 1
}

if ! is_syswatch_running; then
	[ -x "$SYSWATCH_BIN" ] || exit 1
	"$SYSWATCH_BIN" -p "$SYSWATCH_CONF" >/dev/null 2>&1 &
fi
