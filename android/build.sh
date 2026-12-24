# APK without the Android SDK: Ubuntu packages aapt, dalvik-exchange, zipalign, apksigner and the framework from Maven Central (lib/aa.jar = android-all 14). Password of the key: tools/key.txt
set -e;cd "$(dirname "$0")";rm -rf o;mkdir -p o/c o/g o/assets
python3 tools/page.py o/assets/index.html
aapt package -f -m -J o/g -M AndroidManifest.xml -S res -A o/assets -I lib/aa.jar -F o/u.apk
javac --release 8 -encoding UTF-8 -Xlint:-options -cp lib/aa.jar -d o/c o/g/ua/s1bw/app/R.java src/ua/s1bw/app/{Core,Rec,Device,Keeper,MainActivity}.java
dalvik-exchange --dex --min-sdk-version=26 --output=o/classes.dex o/c
(cd o && aapt add u.apk classes.dex >/dev/null)
zipalign -f -p 4 o/u.apk o/a.apk
P=$(cat tools/key.txt);N=S1BW_$(sed -n 's/.*versionName="\([^"]*\)".*/\1/p' AndroidManifest.xml).apk
apksigner sign --ks tools/s1bw.jks --ks-pass "pass:$P" --out o/$N o/a.apk;apksigner verify --verbose --print-certs o/$N | head -6;ls -l o/$N
