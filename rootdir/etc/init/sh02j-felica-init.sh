#!/system/bin/sh
set -eu

app_dir=/data/user_de/0/jp.co.sharp.android.felicalockcontrol
app_uid=$(stat -c %u "$app_dir")
case "$app_uid" in
    ''|*[!0-9]*) exit 1 ;;
esac
[ "$app_uid" -ge 10000 ] || exit 1

[ -d /data/misc/osaifu ] && [ ! -L /data/misc/osaifu ] || exit 1
chown -h "$app_uid":4003 /data/misc/osaifu
chmod 0770 /data/misc/osaifu

if [ -f /data/misc/osaifu/osaifu.cfg ] && [ ! -L /data/misc/osaifu/osaifu.cfg ]; then
    chown -h "$app_uid":4003 /data/misc/osaifu/osaifu.cfg
fi
if [ -d /durable/felica ] && [ ! -L /durable/felica ]; then
    chown -h "$app_uid":4003 /durable/felica
    if [ -f /durable/felica/FCL.dat ] && [ ! -L /durable/felica/FCL.dat ]; then
        chown -h "$app_uid":4003 /durable/felica/FCL.dat
    fi
fi

attempt=0
while [ "$attempt" -lt 15 ] && [ "$(getprop nfc.detectNfcServiceInitErr)" != true ]; do
    attempt=$((attempt + 1))
    sleep 2
done
[ "$(getprop nfc.detectNfcServiceInitErr)" = true ] || exit 1

attempt=0
while [ "$attempt" -lt 15 ]; do
    if [ "$(getprop nfc.detectNfcServiceInitErr)" = false ]; then
        setprop sys.sh02j.felica_init_ready 1
        exit 0
    fi
    cmd activity broadcast --user 0 -a jp.co.sharp.android.telephony.action.SIM_STATE_CHANGED_ABSENT >/dev/null
    attempt=$((attempt + 1))
    sleep 2
done
exit 1
