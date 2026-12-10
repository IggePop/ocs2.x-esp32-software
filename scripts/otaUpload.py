# Upload over WiFi for env:OCS2-ESP32-OTA: sends the firmware to the upload page /ota of the webinterface
# (POST /fupl?ota=1), the mainboard restarts itself afterwards.
#   pio run -e OCS2-ESP32-OTA -t upload --upload-port <ip or hostname.local>
# Login (if set in the webinterface): environment variable OCS2_LOGIN=user:password
Import("env")
import base64
import os
import uuid
import urllib.error
import urllib.request


def ota_upload(source, target, env):
    firmware = str(source[0])
    host = env.subst("$UPLOAD_PORT") or "OCS2.local"
    url = "http://" + host + "/fupl?ota=1"
    with open(firmware, "rb") as f:
        data = f.read()

    boundary = uuid.uuid4().hex
    body = (
        ("--" + boundary + "\r\n"
         "Content-Disposition: form-data; name=\"fupload\"; filename=\"" + os.path.basename(firmware) + "\"\r\n"
         "Content-Type: application/octet-stream\r\n\r\n").encode()
        + data
        + ("\r\n--" + boundary + "--\r\n").encode()
    )
    request = urllib.request.Request(url, data=body, method="POST")
    request.add_header("Content-Type", "multipart/form-data; boundary=" + boundary)
    login = os.environ.get("OCS2_LOGIN", "")
    if login:
        request.add_header("Authorization", "Basic " + base64.b64encode(login.encode()).decode())

    print("Uploading %s (%d bytes) to %s" % (firmware, len(data), url))
    try:
        with urllib.request.urlopen(request, timeout=120) as response:
            text = response.read().decode(errors="replace")
    except urllib.error.HTTPError as e:
        if e.code == 401:
            print("Error: login required - set the environment variable OCS2_LOGIN=user:password")
        else:
            print("Error: HTTP %d" % e.code)
        return 1
    except Exception as e:
        print("Error: %s" % e)
        return 1
    if "successful" not in text:
        print("Error: the mainboard reported: " + text[text.find("Firmware update"):][:300])
        return 1
    print("Firmware update successful, the mainboard restarts now")
    return 0


env.Replace(UPLOADCMD=ota_upload)
