# PacBot_PAI_Project
An Arduino line-following robot that plays Pac-Man: it follows a taped maze, stops for ghosts, collects magnet pellets, and shows its score on an LCD.
PacBot is our semester project: a small autonomous robot that turns a taped maze into a Pac-Man game. It runs on an Arduino Uno with two IR sensors, an ultrasonic sensor, a reed switch, an I2C LCD and a buzzer, and drives through an L298N motor driver.

You press Start and PacBot takes over. It follows the black line and stops with a beep when a "ghost" gets in the way, then carries on once the ghost is moved. It picks up pellets (magnets taped to the track) with a reed switch under the chassis, which adds to the score on the LCD. When it reaches the black finish bar, it stops and shows the final score.

What's inside

Line following with two IR sensors and two speeds (straight and turn)
Ghost detection with an HC-SR04, stopping within 15 cm
Pellet scoring with a reed switch (+1 per magnet)
Finish detection with both IR sensors on black
LCD status and score, plus buzzer feedback

Built with: Arduino Uno, L298N, 2 IR sensors, HC-SR04, reed switch, 16x2 I2C LCD, passive buzzer, 2x 18650 cells.

How to run it: open PacBot.ino in the Arduino IDE, install the LiquidCrystal_I2C library, upload to an Uno, and press the button to start. Serial debug runs at 115200 baud.

Built by Ayesha Aziz, Haroon Rohail, Mahnoor Malik, Sarah Shafqat and Gaiti Afroz.
