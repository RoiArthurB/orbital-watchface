#!/usr/bin/env bash
set -uo pipefail
GB=$GB_PKG
GBA=nodomain.freeyourgadget.gadgetbridge
APP=io.github.roiarthurb.orbital
ADDR="10.0.2.2:$PEBBLE_PORT"

adb root
sleep 3
adb wait-for-device
adb install -r -g gadgetbridge.apk
adb install -r -g app-release.apk

adb shell am start -n $GB/$GBA.activities.ControlCenterv2
sleep 20
adb shell am force-stop $GB
uid=$(adb shell stat -c %u /data/data/$GB)
db=/data/data/$GB/databases/Gadgetbridge
adb shell "sqlite3 $db \"INSERT INTO DEVICE (NAME, MANUFACTURER, IDENTIFIER, TYPE, TYPE_NAME) VALUES ('Pebble emulator', 'Pebble', '$ADDR', 1, 'PEBBLE');\""
adb shell "sqlite3 $db 'SELECT * FROM DEVICE;'"
prefs=/data/data/$GB/shared_prefs
main=$prefs/${GB}_preferences.xml
adb shell "test -f $main || printf '<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\" ?>\n<map>\n</map>\n' > $main"
adb shell "sed -i 's|</map>|<boolean name=\"prefs_key_allow_bluetooth_intent_api\" value=\"true\" />\n</map>|' $main"
adb shell "printf '<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\" ?>\n<map>\n<boolean name=\"$PEBBLEKIT_KEY\" value=\"true\" />\n</map>\n' > '$prefs/devicesettings_$ADDR.xml'"
adb shell "chown -R $uid:$uid $prefs && restorecon -R $prefs"
adb shell "cat $main; ls -la $prefs"

now=$(date +%s)
ms() { echo $(((now + $1) * 1000)); }
adb shell content insert --uri "'content://com.android.calendar/calendars?caller_is_syncadapter=true&account_name=ci&account_type=LOCAL'" \
  --bind account_name:s:ci --bind account_type:s:LOCAL --bind name:s:Work --bind calendar_displayName:s:Work \
  --bind calendar_color:i:-26368 --bind calendar_access_level:i:700 --bind ownerAccount:s:ci --bind visible:i:1 --bind sync_events:i:1
cal=$(adb shell content query --uri content://com.android.calendar/calendars --projection _id | grep -o '_id=[0-9]*' | tail -1 | cut -d= -f2)
ev() { adb shell content insert --uri content://com.android.calendar/events --bind calendar_id:i:$cal --bind "title:s:'$1'" \
  --bind dtstart:l:$(ms $2) --bind dtend:l:$(ms $3) --bind eventTimezone:s:UTC; }
ev "Budget review - draft v3 - TENTATIVE" 4500 8100
ev "Café break" 14400 16200
adb shell content query --uri content://com.android.calendar/events --projection title:dtstart

adb shell am start -n $APP/.SettingsActivity
sleep 5
adb shell am start -n $GB/$GBA.activities.ControlCenterv2
sleep 10
adb shell am broadcast -a $GBA.BLUETOOTH_CONNECT --es EXTRA_DEVICE_ADDRESS "$ADDR"
sleep 30
adb logcat -d | grep -E "PebbleIoThread|PebbleProtocol" | grep -v "^\s*at " | tail -15 | cut -c1-300
adb shell cmd jobscheduler run -f $APP 1
sleep 20
adb logcat -d | grep -o 'json string: .*' | tail -1 | sed 's/^json string: //' > msg.json
cat msg.json
test -s msg.json && echo "RESULT Gadgetbridge received the companion's message: yes" || { echo "RESULT Gadgetbridge received the companion's message: no"; exit 1; }
