#include "wled.h"
#include <math.h>
#if defined(USERMOD_DHT_MQTT) && defined(WLED_DISABLE_MQTT)
#error "This user mod requires MQTT to be enabled."
#endif

#include <dht_nonblocking.h>

// USERMOD_DHT_DHTTYPE:
//   11   // DHT 11
//   21   // DHT 21
//   22   // DHT 22  (AM2302), AM2321 *** default
#ifndef USERMOD_DHT_DHTTYPE
#define USERMOD_DHT_DHTTYPE 22
#endif

#if USERMOD_DHT_DHTTYPE == 11
#define DHTTYPE DHT_TYPE_11
#elif USERMOD_DHT_DHTTYPE == 21
#define DHTTYPE DHT_TYPE_21
#elif USERMOD_DHT_DHTTYPE == 22
#define DHTTYPE DHT_TYPE_22
#endif

// Connect pin 1 (on the left) of the sensor to +5V
//   NOTE: If using a board with 3.3V logic like an Arduino Due connect pin 1
//   to 3.3V instead of 5V!
// Connect pin 2 of the sensor to whatever your DHTPIN is
//   NOTE: Pin defaults below are for QuinLed Dig-Uno's Q2 on the board
// Connect pin 4 (on the right) of the sensor to GROUND
//   NOTE: If using a bare sensor (AM*), Connect a 10K resistor from pin 2
//   (data) to pin 1 (power) of the sensor. DHT* boards have the pullup already

#ifdef USERMOD_DHT_PIN
#define DHTPIN USERMOD_DHT_PIN
#else
#ifdef ARDUINO_ARCH_ESP32
#define DHTPIN 21
#else //ESP8266 boards
#define DHTPIN 4
#endif
#endif

// the frequency to check sensor, 1 minute
#ifndef USERMOD_DHT_MEASUREMENT_INTERVAL
#define USERMOD_DHT_MEASUREMENT_INTERVAL 60000
#endif

// how many seconds after boot to take first measurement, 90 seconds
// 90 gives enough time to OTA update firmware if this crashes
#ifndef USERMOD_DHT_FIRST_MEASUREMENT_AT
#define USERMOD_DHT_FIRST_MEASUREMENT_AT 90000
#endif

// Retry a sensor that was marked unavailable instead of leaving the usermod
// disabled for the rest of the boot session. The retry interval can be
// overridden by the target build when a different service policy is needed.
#ifndef USERMOD_DHT_RETRY_INTERVAL
#define USERMOD_DHT_RETRY_INTERVAL (5 * USERMOD_DHT_MEASUREMENT_INTERVAL)
#endif

// from COOLDOWN_TIME in dht_nonblocking.cpp
#define DHT_TIMEOUT_TIME 10000

DHT_nonblocking dht_sensor(DHTPIN, DHTTYPE);

class UsermodDHT : public Usermod {
  private:
    uint32_t nextReadTime = 0;
    uint32_t lastReadTime = 0;
    uint32_t nextRetryTime = 0;
    float humidity = 0, temperature = 0;
    bool initializing = true;
    bool disabled = false;
    bool hasValidReading = false;

    // millis() wraps roughly every 49.7 days on the target. Signed-delta
    // comparison keeps deadlines correct across that rollover as long as
    // individual scheduling intervals remain below 2^31 ms.
    static bool timeReached(uint32_t now, uint32_t deadline) {
      return (int32_t)(now - deadline) >= 0;
    }

    static uint32_t timeUntil(uint32_t now, uint32_t deadline) {
      return timeReached(now, deadline) ? 0U : (uint32_t)(deadline - now);
    }

    #ifdef USERMOD_DHT_MQTT
    char dhtMqttTopic[64];

    void formatValue(char *buffer, size_t bufferSize, float value) {
      if (bufferSize == 0) return;
      if (isnan(value)) {
        strlcpy(buffer, "nan", bufferSize);
        return;
      }

      // Keep the wire format stable without enabling printf float support.
      int32_t scaled = (int32_t)(value * 100.0f + (value >= 0.0f ? 0.5f : -0.5f));
      bool negative = scaled < 0;
      uint32_t magnitude = negative ? (uint32_t)(-(int64_t)scaled) : (uint32_t)scaled;
      snprintf(buffer, bufferSize, "%s%lu.%02lu",
               negative ? "-" : "",
               (unsigned long)(magnitude / 100),
               (unsigned long)(magnitude % 100));
    }

    void publishStatus(const char *status) {
      if (!WLED_MQTT_CONNECTED) return;
      char topic[sizeof(dhtMqttTopic)];
      snprintf(topic, sizeof(topic), "%s/status", dhtMqttTopic);
      mqtt->publish(topic, 0, true, status);
    }

    void publishReadings() {
      if (!WLED_MQTT_CONNECTED || !hasValidReading) return;

      char topic[sizeof(dhtMqttTopic)];
      char value[16];

      formatValue(value, sizeof(value), temperature);
      snprintf(topic, sizeof(topic), "%s/temperature", dhtMqttTopic);
      mqtt->publish(topic, 0, false, value);

      formatValue(value, sizeof(value), humidity);
      snprintf(topic, sizeof(topic), "%s/humidity", dhtMqttTopic);
      mqtt->publish(topic, 0, false, value);
    }

    // Publish one numeric JSON message for the RK3506 client. The existing
    // component topics remain available for compatibility, while this topic
    // avoids making the controller correlate two independent text messages.
    void publishJsonReading(bool valid) {
      if (!WLED_MQTT_CONNECTED) return;

      char temperatureValue[16];
      char humidityValue[16];
      char payload[96];
      formatValue(temperatureValue, sizeof(temperatureValue), temperature);
      formatValue(humidityValue, sizeof(humidityValue), humidity);
      snprintf(payload, sizeof(payload),
               "{\"temperature\":%s,\"humidity\":%s,\"valid\":%s}",
               temperatureValue, humidityValue, valid ? "true" : "false");
      mqtt->publish(dhtMqttTopic, 0, false, payload);
    }
    #endif

    #ifdef USERMOD_DHT_STATS
    uint32_t nextResetStatsTime = 0;
    uint16_t updates = 0;
    uint16_t clean_updates = 0;
    uint16_t errors = 0;
    uint32_t maxDelay = 0;
    uint32_t currentIteration = 0;
    uint32_t maxIteration = 0;
    #endif

  public:
    void setup() {
      const uint32_t now = millis();
      nextReadTime = now + USERMOD_DHT_FIRST_MEASUREMENT_AT;
      lastReadTime = now;
      #ifdef USERMOD_DHT_MQTT
      snprintf(dhtMqttTopic, sizeof(dhtMqttTopic), "%s/dht", mqttDeviceTopic);
      #endif
      #ifdef USERMOD_DHT_STATS
      nextResetStatsTime = now + 60UL * 60UL * 1000UL;
      #endif
    }

    void loop() {
      uint32_t now = millis();

      if (disabled) {
        if (!timeReached(now, nextRetryTime)) return;

        // A transient wiring or sensor fault should not permanently disable
        // the node. Retry from a clean measurement state and publish the
        // recovered status after a successful sample.
        disabled = false;
        initializing = true;
        nextReadTime = now;
      }

      if (!timeReached(now, nextReadTime)) return;

      #ifdef USERMOD_DHT_STATS
      if (timeReached(now, nextResetStatsTime)) {
        nextResetStatsTime = now + 60UL * 60UL * 1000UL;
        errors = 0;
        updates = 0;
        clean_updates = 0;
      }
      uint32_t dcalc = millis();
      if (currentIteration == 0) currentIteration = millis();
      #endif

      float tempC;
      if (dht_sensor.measure(&tempC, &humidity)) {
        #ifdef USERMOD_DHT_CELSIUS
        temperature = tempC;
        #else
        temperature = tempC * 9 / 5 + 32;
        #endif

        hasValidReading = true;
        disabled = false;

        #ifdef USERMOD_DHT_MQTT
        if (WLED_MQTT_CONNECTED) {
          publishJsonReading(true);
          publishReadings();
          publishStatus("online");
        }
        #endif

        now = millis();
        nextReadTime = now + USERMOD_DHT_MEASUREMENT_INTERVAL;
        lastReadTime = now;
        initializing = false;

        #ifdef USERMOD_DHT_STATS
        uint32_t icalc = millis() - currentIteration;
        if (icalc > maxIteration) maxIteration = icalc;
        if (icalc > DHT_TIMEOUT_TIME) {
          errors += icalc / DHT_TIMEOUT_TIME;
        } else {
          clean_updates += 1;
        }
        updates += 1;
        currentIteration = 0;
        #endif
      }

      #ifdef USERMOD_DHT_STATS
      dcalc = millis() - dcalc;
      if (dcalc > maxDelay) maxDelay = dcalc;
      #endif

      now = millis();
      if ((uint32_t)(now - lastReadTime) > 10UL * USERMOD_DHT_MEASUREMENT_INTERVAL) {
        disabled = true;
        nextRetryTime = now + USERMOD_DHT_RETRY_INTERVAL;
        #ifdef USERMOD_DHT_MQTT
        publishJsonReading(false);
        publishStatus("offline");
        #endif
      }
    }

    void onMqttConnect(bool sessionPresent) {
      (void)sessionPresent;
      #ifdef USERMOD_DHT_MQTT
      if (hasValidReading && !disabled) {
        publishJsonReading(true);
        publishReadings();
        publishStatus("online");
      } else if (disabled) {
        publishJsonReading(false);
        publishStatus("offline");
      }
      #endif
    }

    void addToJsonInfo(JsonObject& root) {
      JsonObject user = root["u"];
      if (user.isNull()) user = root.createNestedObject("u");

      JsonArray temp = user.createNestedArray("Temperature");
      JsonArray hum = user.createNestedArray("Humidity");
      JsonArray status = user.createNestedArray("Status");

      if (disabled) {
        temp.add("offline");
        hum.add("offline");
        status.add("offline");
        status.add("retry scheduled");
        return;
      }

      status.add(initializing ? "initializing" : "online");
      const uint32_t now = millis();

      #ifdef USERMOD_DHT_STATS
      JsonArray next = user.createNestedArray("next");
      if (!timeReached(now, nextReadTime)) {
        next.add(timeUntil(now, nextReadTime) / 1000);
        next.add(" sec until read");
      } else {
        next.add((uint32_t)(now - nextReadTime) / 1000);
        next.add(" sec active reading");
      }

      JsonArray last = user.createNestedArray("last");
      last.add((uint32_t)(now - lastReadTime) / 60000);
      last.add(" min since read");

      JsonArray err = user.createNestedArray("errors");
      err.add(errors);
      err.add(" Errors");

      JsonArray upd = user.createNestedArray("updates");
      upd.add(updates);
      upd.add(" Updates");

      JsonArray cupd = user.createNestedArray("cleanUpdates");
      cupd.add(clean_updates);
      cupd.add(" Updates");

      JsonArray iter = user.createNestedArray("maxIter");
      iter.add(maxIteration);
      iter.add(" ms");

      JsonArray delay = user.createNestedArray("maxDelay");
      delay.add(maxDelay);
      delay.add(" ms");
      #endif

      if (initializing) {
        const uint32_t secondsUntilRead = timeUntil(now, nextReadTime) / 1000;
        temp.add(secondsUntilRead);
        temp.add(" sec until read");
        hum.add(secondsUntilRead);
        hum.add(" sec until read");
        return;
      }

      hum.add(humidity);
      hum.add("%");

      temp.add(temperature);
      #ifdef USERMOD_DHT_CELSIUS
      temp.add("°C");
      #else
      temp.add("°F");
      #endif
    }

    uint16_t getId() {
      return USERMOD_ID_DHT;
    }
};

static UsermodDHT dht;
REGISTER_USERMOD(dht);
