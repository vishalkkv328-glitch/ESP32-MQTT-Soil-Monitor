"""Save every MQTT reading to data.csv (evidence that data arrived)."""
import csv
import json
from datetime import datetime

import paho.mqtt.client as mqtt

BROKER = "broker.hivemq.com"
TOPIC = "soilproj-vk-7f3a/readings"
FIELDS = ["received_at", "boot", "seq", "age_s", "raw", "moisture", "dropped"]
seen = set()


def on_connect(client, userdata, flags, reason_code, properties):
    print("connected:", reason_code)
    client.subscribe(TOPIC)


def on_message(client, userdata, message):
    try:
        data = json.loads(message.payload)
        key = (data["boot"], data["seq"])
    except (ValueError, KeyError, TypeError):
        return
    if key in seen:  # resent message
        return
    seen.add(key)
    row = {"received_at": datetime.now().isoformat(timespec="seconds"), **data}
    with open("data.csv", "a", newline="") as f:
        writer = csv.DictWriter(f, FIELDS, extrasaction="ignore")
        if f.tell() == 0:
            writer.writeheader()
        writer.writerow(row)
    print(row)


client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
client.on_connect = on_connect
client.on_message = on_message
client.connect(BROKER, 1883)
client.loop_forever()
