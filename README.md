# TeachRoute website on the Uno R4 WiFi

The Arduino hosts the controls directly over its own Wi-Fi. A phone or laptop opens the website in a browser. The built-in route and sonar logic run on the Uno.

## First connection

1. Extract the ZIP and open `TeachRouteWebsite/TeachRouteWebsite.ino` in Arduino IDE. Keep both header files in the same folder. Select **Arduino UNO R4 WiFi**. Set your own **AP_PASSWORD** of 8–63 characters in the sketch. Upload with the motor battery switched off. [Arduino Uno R4 WiFi](https://docs.arduino.cc/hardware/uno-r4-wifi/)
2. Open Serial Monitor at **115200 baud**. Find the line starting with **TeachRoute website**. On the phone or laptop, connect to **TeachRoute** in Wi-Fi settings and enter the password you set. If the device reports that this network has no internet, choose to stay connected.
3. In your browser, open the **http://** address shown in Serial Monitor. It is often **http://192.168.4.1**, so use the printed value if it differs. You can unplug the laptop USB cable once the Uno has a suitable portable USB supply.
4. With the wheels raised, turn motor power on. Open **Manual drive**, select **Enable drive**, and briefly hold **Forward**. Release the button and verify the wheels stop. Check **Reverse** next. The updated sketch inverts the electrical polarity on both motor channels to match this chassis. If only one side still turns in the wrong direction, change that side's `INVERT_LEFT` or `INVERT_RIGHT` setting and re-upload. Keep one device in control. The red **Stop** button disables drive. Manual controls time out without fresh commands, and automatic driving stops if the webpage stops checking in.

If the browser times out, test with the Uno powered by USB and the motor battery off. Connect to **TeachRoute**, choose **Stay connected** if your phone reports no internet, and keep one control tab open in the foreground. A stable page on USB followed by disconnects when motors start points to a possible power drop or electrical noise. If it still drops on USB, note whether **Manual signal lost**, **Browser link lost**, or **Control delay** is displayed.

## Wiring

| Uno pins | Module pins |
|---|---|
| D5, D7, D8 | L298N ENA, IN1, IN2 |
| D6, D9, D10 | L298N ENB, IN3, IN4 |
| D2, D3 | Front HC-SR04 TRIG, ECHO |
| D4, D11 | Optional rear HC-SR04 TRIG, ECHO |
| 5 V, GND | VCC and GND on each HC-SR04 |
| GND | L298N ground and motor-battery negative |

The L298N motor supply comes from the motor battery. The Uno has its own suitable USB supply. Remove the L298N ENA and ENB jumpers before wiring PWM. Set the driver's separate logic-supply jumper per the module, and verify motor and battery ratings before pairing motors. Left motors use OUT1/OUT2. Right motors use OUT3/OUT4. [L298 datasheet](https://www.st.com/resource/en/datasheet/l298.pdf)

## Timed driving and sonar

The road rectangle is **180 × 110 cm**. Measure waypoint coordinates in centimetres from its top-left corner.

| Waypoint | Right | Down |
|---|---:|---:|
| K | 25 | 75 |
| J | 76 | 75 |
| B | 76 | 25 |
| D | 155 | 25 |
| S | 155 | 75 |

1. Open **Calibrate car**. Set the left and right motor power, using **102 of 255** as the starting value for each side. With drive off, save. Raise the wheels and check forward direction. Change the polarity checkbox for any side that rotates backward. If the car veers during a floor test, make a small power adjustment and repeat the straight test.
2. On clear floor, use the four **one-second tests**. Re-enable drive before each test. Measure forward and reverse distance in centimetres and left and right turns in degrees. Enter those four measurements in the corresponding fields. For example, an 18° left turn in one second means a 90° left turn takes about five seconds. If a test reports a sonar stop or connection loss, discard that measurement.
3. Use the live sonar readings with a flat box and ruler to check the fitted sensors. Set the front, rear, and turning stop distances. The optional rear field appears when rear sonar is enabled in the sketch. Check rear clearance yourself for manual or test reversing with one sensor.
4. With drive off, select **Save calibration**. The Uno stores the values in EEPROM. The website displays the estimated times for both 90° turns. Repeat the timing measurements after changing motor power. Use **J → B** to verify a 90° left turn in automatic mode.

Settings saved by older versions are used as starting values. The old straight rate applies in both directions and the old turn rate applies to both turns until you save independent values.

Calibration accepts zero and positive whole numbers within each field's displayed range. A zero travel or turn rate means that motion has yet to be measured for automatic routes. Zero motor power disables that side. A zero ultrasonic distance disables that cutoff.

In **Manual drive**, the **Speed** slider sets motor power as a percentage of the saved per-motor power. The selected power applies while a direction is held. The one-second calibration tests use the saved motor power continuously. Enter the actual test results, such as 30 degrees for a turn that rotates 30° in one second.

Automatic routes cap the **estimated** drive speed at **5 cm/s** and aim for **30°/s** on turns. The Uno scales motor PWM using the measured rates, rounding power down. With timed driving, actual speed varies with the battery, floor, and friction. A strict physical limit requires wheel-speed feedback.

**Front bumper points** sets the car's starting heading relative to the map. At J, select **Right** if the front bumper points toward S, or **Up** if it points toward B. The Uno uses that starting heading to decide how far to turn.

For the first detour, open **Automatic route** and place the car at **J** facing **right** toward **S**. Choose **J**, **Right**, and **Set start**, then enable drive. With the road clear, choose **S** and press **Go to destination**. Return the car to J and set the start again. Place a flat box inside the measured front-sensor stop range while leaving room to turn. The Uno closes **J → S** and takes **J → B → D → S**. When you remove the box, use **Obstacle recovery → Reopen blocked roads**.

If the car cannot take a detour, it waits in place with the destination active. It resumes the interrupted movement after three new clear sonar readings. Clearance means a reading more than 5 cm beyond the configured stop distance, or no echo. Keep the browser open and the car in place while it waits. **Stop** or loss of the browser connection cancels the trip. Automatic backing along the current road requires a tested second sensor and `USE_REAR_SONAR = true`. It stops if rear clearance is lost during a retreat.

The Uno estimates arrival from motor run time. Wheel slip and battery changes can shift the stopping point. Verify the sample **25 cm** sonar stop setting against actual braking distance before powered trials, and physically reset the waypoint position between trials.
