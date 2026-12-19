
<div align="center">

# 🤖 IRIS-CV1

### Intelligent Robotic Navigation & Autonomous Control System

**Computer Vision • Robotics • Embedded Systems • Autonomous Navigation**

<br>

<img src="https://img.shields.io/badge/ESP32-Main%20Controller-00878F?style=for-the-badge&logo=espressif&logoColor=white"/>
<img src="https://img.shields.io/badge/ESP32--CAM-Live%20Vision-00878F?style=for-the-badge"/>
<img src="https://img.shields.io/badge/Python-3.x-3776AB?style=for-the-badge&logo=python&logoColor=white"/>
<img src="https://img.shields.io/badge/OpenCV-Computer%20Vision-5C3EE8?style=for-the-badge&logo=opencv&logoColor=white"/>
<img src="https://img.shields.io/badge/Arduino-Embedded%20Systems-00979D?style=for-the-badge&logo=arduino&logoColor=white"/>
<img src="https://img.shields.io/badge/JavaScript-Interactive%20Dashboard-F7DF1E?style=for-the-badge&logo=javascript&logoColor=black"/>

<br><br>

**An intelligent robotic car featuring real-time wireless control, computer vision-based lane navigation, obstacle avoidance, and autonomous parking.**

IRIS-CV1 combines embedded firmware, an ESP32-CAM vision system, a Python-based autonomous navigation engine, and a browser-based control dashboard into a unified robotic platform.

</div>

---

## 📌 About the Project

**IRIS-CV1** is an intelligent robotic car system developed to explore and implement autonomous navigation, computer vision, embedded programming, and real-time robotic control.

The project uses a dual-microcontroller architecture consisting of a main ESP32 controller and an ESP32-CAM module.

The main ESP32 manages motor movement, sensors, wireless communication, and the control interface, while the ESP32-CAM provides live video streaming for remote monitoring and computer vision processing.

A Python-based computer vision system processes the camera feed to identify lane boundaries, estimate the vehicle's position relative to the lane, detect parking spaces, and calculate appropriate movement commands.

The system supports both manual and autonomous operating modes, allowing users to control the vehicle through a browser dashboard or execute intelligent navigation routines using a connected laptop.

### 🎯 Project Objectives

- Develop an intelligent robotic vehicle with wireless remote-control capabilities.
- Implement a dual-ESP32 architecture for distributed hardware functionality.
- Integrate live video streaming using ESP32-CAM.
- Develop computer vision algorithms for lane detection and navigation.
- Implement autonomous lane-following functionality.
- Detect obstacles using ultrasonic distance sensing and camera-based visual information.
- Develop an autonomous parking mechanism using visual lane and parking-slot detection.
- Implement mecanum-wheel movement for multidirectional navigation.
- Build a real-time browser-based dashboard for vehicle monitoring and control.
- Establish communication between microcontrollers, laptops, and mobile devices.
- Implement safety mechanisms such as command timeouts and automatic braking.
- Develop simulation tools to evaluate navigation logic before physical testing.

---

## 🚀 Key Features

### 1. Wireless Robotic Control

- Dedicated Wi-Fi access point hosted by the main ESP32.
- Browser-based vehicle control without requiring a dedicated mobile application.
- Real-time communication through WebSocket.
- Remote movement control using keyboard or on-screen joystick.
- Five selectable speed gears.
- Forward, backward, sideways, diagonal, and rotational movement.
- Individual motor testing and emergency STOP functionality.

### 2. Computer Vision-Based Navigation

- Live video acquisition from ESP32-CAM.
- Lane boundary detection using OpenCV.
- Adaptive lane-width estimation and lane-centre calculation.
- Vehicle alignment and steering correction.
- Support for straight and curved lanes.
- Handling of partially missing lane markings using remembered lane geometry.

### 3. Autonomous Driving Modes

| Mode | Description |
|---|---|
| Manual | User-controlled multidirectional movement |
| Auto | Laptop-assisted computer vision control |
| Track | On-board line-following using IR sensors |
| Avoid | On-board obstacle avoidance using ultrasonic sensing |
| Follow | Distance-based object-following behaviour |
| Lane | Computer vision-based autonomous lane following |
| Park | Computer vision-based autonomous parking |

### 4. Obstacle Detection & Avoidance

- Ultrasonic distance measurement and configurable obstacle thresholds.
- Automatic forward-motion braking and progressive speed reduction near obstacles.
- On-board obstacle avoidance using directional scanning through vehicle rotation.
- Camera-assisted obstacle identification during autonomous lane navigation.
- Lateral movement to navigate around detected obstacles where sufficient space is available.

### 5. Autonomous Parking

- Visual identification of parking-slot boundaries.
- Detection of parking openings on the left or right side.
- Estimation of parking-slot dimensions.
- Camera-angle adjustment during parking.
- Automatic vehicle alignment, controlled sideways movement, and rotation.
- Entry into the detected parking space and parking completion detection.

### 6. Real-Time Monitoring Dashboard

- Live camera feed.
- Vehicle connection status and current driving mode.
- Speed gear information and individual motor telemetry.
- Ultrasonic distance readings and IR line sensor values.
- Camera tilt controls.
- LED and buzzer controls.
- Configurable braking settings.
- Wheel testing utilities and event monitoring.

### 7. Simulation & Testing

- Virtual robotic vehicle simulation and simulated camera perspective.
- Lane-following validation and curved-lane navigation.
- Obstacle detection and avoidance scenarios.
- Left and right parking scenarios.
- Camera-view and vehicle-speed robustness testing.
- Mock ESP32 and ESP32-CAM services for development without physical hardware.

---

## 🏗️ System Architecture

IRIS-CV1 follows a distributed architecture in which hardware control, video acquisition, computer vision, and user interaction are handled by separate components.

### Architecture Overview

```text
                  USER INTERFACE
                         |
             Laptop / Mobile Browser
                         |
                IRIS-CV1 Dashboard
                         |
                 Wi-Fi Connection
                         |
             MAIN ESP32 CONTROLLER
                         |
          +--------------+--------------+
          |              |              |
      WebSocket       Sensors       Motor Control
      Server          System            |
          |              |         Mecanum Motors
          |          +---+----+
          |          |        |
          |       Ultrasonic  IR Sensors
          |       Sensor      (L/C/R)
          |
          +--------------------------+
          |                          |
      ESP32-CAM                 Python Laptop
          |                          |
      Live Video                 OpenCV
      Streaming                      |
          |                    Lane Detection
          |                    Parking Detection
          |                    Obstacle Analysis
          |                          |
          +------ Camera Feed -------+
                                     |
                              Autopilot Engine
                                     |
                              Driving Commands
                                     |
                               Main ESP32
                                     |
                              Motor Movement
```

### Main Components

| Component | Responsibilities |
|---|---|
| Main ESP32 Controller | Wi-Fi access point, dashboard hosting, WebSocket communication, motor control, sensors, telemetry and safety mechanisms |
| ESP32-CAM Module | Camera capture, Wi-Fi connection, MJPEG video streaming and camera configuration |
| Python Computer Vision Engine | Camera frame processing, lane and parking detection, visual analysis and autonomous movement calculations |
| Browser Dashboard | Remote vehicle operation, live video monitoring, telemetry and operating-mode selection |

---

## 🧠 Computer Vision & Autonomous Navigation

The computer vision subsystem is implemented using Python and OpenCV. It processes the live camera feed and extracts information required for autonomous movement.

### Lane Detection

The lane detection pipeline follows these steps:

1. Acquire frames from the ESP32-CAM video stream.
2. Process the image to identify potential lane markings.
3. Filter visual regions based on lane-line characteristics.
4. Identify left and right lane boundaries.
5. Estimate lane width and calculate the lane centre.
6. Estimate the vehicle's lateral offset.
7. Determine lane direction and heading.
8. Pass visual information to the autonomous pilot.

The system uses adaptive lane-width estimation to retain useful lane geometry when one boundary temporarily disappears. It is designed to work with contrasting tape markings rather than relying on a single fixed tape colour.

### Lane Following

The `Pilot` module uses information generated by the lane detection system to calculate vehicle movement.

The navigation controller considers:

- Lateral displacement from the lane centre.
- Lane heading and direction.
- Forward movement.
- Steering corrections.
- Obstacle proximity.
- Loss of lane visibility.

Movement commands are generated using forward velocity, lateral velocity, and rotational velocity.

### Obstacle Handling

- Monitor ultrasonic distance.
- Identify objects in the visual driving corridor.
- Calculate lateral avoidance movement.
- Adjust the driving path.
- Return towards the lane centre after passing an obstacle.

If the available space is insufficient, the navigation logic is designed to stop rather than continue through an obstructed path.

### Autonomous Parking

1. Search for a parking opening while following the lane.
2. Identify the side of the parking space.
3. Approach the detected opening.
4. Rotate towards the parking area.
5. Align with the parking-slot boundary.
6. Identify the opening and estimate its dimensions.
7. Move laterally to centre the vehicle.
8. Enter the parking space.
9. Stop when the parking sequence is completed.

The camera tilt servo is also used to adjust the viewing angle during the parking process.

---

## ⚙️ Hardware Components

| Component | Purpose |
|---|---|
| ESP32 Development Board | Main vehicle controller |
| ESP32-CAM (AI Thinker) | Camera capture and live streaming |
| Mecanum Wheel System | Multidirectional vehicle movement |
| Four DC Motors | Vehicle propulsion |
| Motor Controller | Motor direction and speed control |
| HC-SR04 Ultrasonic Sensor | Distance measurement and obstacle detection |
| Three IR Line Sensors | On-board line detection |
| Servo Motor | Camera tilt adjustment |
| LEDs | Visual indicators |
| Buzzer | Audio feedback |
| Battery Supply | Vehicle power |
| USB-to-Serial Interface | Firmware programming and debugging |

### Mecanum-Wheel Movement

The vehicle uses four mecanum wheels, allowing movement in multiple directions without requiring conventional steering.

Supported movements include:

- Forward and backward.
- Left and right strafing.
- Clockwise and anticlockwise rotation.
- Diagonal forward and backward movement.

The motor-mixing implementation calculates individual wheel speeds from three movement components:

- `vx` — lateral movement.
- `vy` — forward/backward movement.
- `w` — rotational movement.

The resulting motor commands are normalized and adjusted according to the selected gear and motor operating range.

---

## 💻 Software & Technologies

### Embedded Systems

| Technology | Implementation |
|---|---|
| C++ | ESP32 firmware |
| Arduino IDE | Firmware development and uploading |
| ESP32 Arduino Core | Microcontroller programming |
| WebSockets | Real-time communication |
| ArduinoJson | JSON message handling |
| ESP32Servo | Servo motor control |
| ESP32 HTTP Server | Camera streaming and endpoints |

### Computer Vision & Automation

| Technology | Implementation |
|---|---|
| Python | Autonomous navigation and testing |
| OpenCV | Image processing and lane detection |
| NumPy | Numerical operations and image calculations |
| Python Socket Programming | Vehicle communication |
| HTTP | Camera streaming and configuration |
| WebSocket | Vehicle command and telemetry exchange |

### Dashboard & Communication

HTML5 · CSS3 · JavaScript · HTTP · WebSocket · JSON · MJPEG Streaming

---

## 📡 Communication Protocol

IRIS-CV1 uses a wireless communication architecture to connect the dashboard, Python navigation engine, main ESP32, and camera module.

### Network Configuration

The main ESP32 creates a dedicated Wi-Fi access point.

| Device / Service | Address |
|---|---|
| Main ESP32 Dashboard | `http://192.168.4.1/` |
| Main ESP32 Status | `http://192.168.4.1/status` |
| Main ESP32 WebSocket | `ws://192.168.4.1:81/` |
| ESP32-CAM | `http://192.168.4.100/` |
| Camera MJPEG Stream | `http://192.168.4.100:81/stream` |
| Camera Status | `http://192.168.4.100/status` |
| Camera Capture | `http://192.168.4.100/capture` |

### WebSocket Communication

The main ESP32 uses JSON-based WebSocket messages for communication.

| Message Type | Function |
|---|---|
| `drive` | Vehicle movement |
| `stop` | Stop movement and exit operating mode |
| `gear` | Change speed gear |
| `mode` | Change driving mode |
| `led` | Control LEDs |
| `buzz` | Activate buzzer |
| `wheel` | Test individual motors |
| `tilt` | Control camera servo |
| `brake` | Configure automatic braking |
| `pilot` | Report laptop autopilot status |
| `ping` | Check communication round-trip time |

Telemetry includes ultrasonic distance, IR sensor readings, current gear, active operating mode, motor speeds, camera tilt position, braking status, and connected Wi-Fi devices.

Telemetry is transmitted at approximately **10 updates per second**.

### Safety Mechanisms

- Movement commands automatically time out after approximately 500 ms without a fresh command.
- The vehicle stops when the driving connection is no longer maintained.
- The STOP command exits autonomous operating modes.
- Automatic braking reduces forward movement when an obstacle approaches the configured threshold.
- Autonomous driving is subject to a maximum gear limit.

---

## 🧪 Testing & Simulation

The project includes dedicated testing utilities to validate communication, camera functionality, and autonomous navigation behaviour.

### Autonomous Navigation Simulation

`sim_autopilot.py` provides a virtual environment that simulates:

- Floor and lane markings.
- Camera perspective.
- Vehicle movement.
- Obstacle positions.
- Parking-slot geometry.

The simulation runs the actual `LaneVision` and `Pilot` implementations rather than using a separate simplified navigation algorithm.

Scenarios cover straight and curved lanes, different tape and floor colours, narrow lanes, missing lane boundaries, obstacle avoidance, stopping when space is insufficient, and left- and right-side parking.

Run:

```bash
python tests/sim_autopilot.py
```

To save annotated simulation frames:

```bash
python tests/sim_autopilot.py --save
```

### Robustness Testing

`sim_sweep.py` evaluates navigation under different simulated conditions, including camera viewing angles, vehicle speeds, lane widths, parking-space dimensions, and obstacle scenarios.

```bash
python tests/sim_sweep.py
```

### Additional Testing Utilities

| Script | Purpose |
|---|---|
| `drive_test.py` | Tests vehicle movement and command timeout behaviour |
| `cam_test.py` | Tests camera connectivity and video frame rate |
| `mock_car.py` | Simulates the vehicle WebSocket interface and camera endpoints |
| `sim_autopilot.py` | Tests autonomous lane following and parking |
| `sim_sweep.py` | Performs robustness testing across multiple simulated configurations |

The testing utilities allow parts of the software to be evaluated without continuously using the physical vehicle.

---

## 🖥️ Control Dashboard

The project includes a browser-based dashboard that acts as the primary user interface.

The dashboard is served directly by the main ESP32 and can be accessed from a laptop or mobile browser connected to the vehicle's Wi-Fi network.

| Dashboard Section | Capabilities |
|---|---|
| Vehicle Controls | Virtual joystick, keyboard movement, directional movement, rotation, five speed gears and emergency stop |
| Autonomous Controls | Track following, obstacle avoidance, distance-based following, computer vision lane following and autonomous parking |
| Hardware Controls | Camera tilt, LED and buzzer control, individual wheel testing and automatic braking configuration |
| Monitoring | Connection status, camera video, motor telemetry, sensor readings, active mode, vehicle status and event log |

---

## 📂 Project Modules

| Directory / File | Description |
|---|---|
| `FIRMWARE/iris_main/` | Main ESP32 firmware |
| `FIRMWARE/iris_cam/` | ESP32-CAM firmware |
| `FIRMWARE/iris_main/config.h` | Hardware pins, Wi-Fi, speed, sensor and safety configuration |
| `FIRMWARE/iris_main/drive_math.h` | Mecanum-wheel movement calculations |
| `FIRMWARE/iris_main/dashboard_html.h` | Dashboard embedded in the main firmware |
| `EXTRAS/dashboard/` | Standalone browser dashboard |
| `EXTRAS/tools/` | Python communication, camera and navigation utilities |
| `EXTRAS/tests/` | Autonomous navigation simulation and robustness tests |
| `EXTRAS/PROTOCOL.md` | WebSocket and camera communication documentation |
| `EXTRAS/SETUP.md` | Firmware installation and operating instructions |
| `EXTRAS/PIN_MAP_FINDINGS.md` | Hardware pin mapping and motor-controller findings |
| `BACKUP/` | Firmware backup and restoration utilities |
| `DRIVERS/CH340/` | USB-to-serial driver files |
| `LIBRARIES/` | Supporting Arduino libraries |
| `VENDOR_ORIGINAL/` | Original vendor firmware and supporting libraries |
| `Guide.txt` | Installation, flashing and operating guide |

---

## ▶️ Installation & Getting Started

### Prerequisites

**Hardware**

- ESP32 development board and AI Thinker ESP32-CAM.
- Compatible four-wheel mecanum robotic car platform.
- Ultrasonic sensor, IR line sensors and servo motor.
- Battery supply and USB programming interfaces.

**Software**

- Arduino IDE and ESP32 Arduino Board Package 2.0.11.
- Python 3, OpenCV and NumPy.
- ArduinoJson 7.x.
- WebSockets library by Markus Sattler.
- ESP32Servo library supplied with the project.

### 1. Clone the Repository

```bash
git clone https://github.com/KuunalMistry/IRIS-CV1-Kit.git
cd IRIS-CV1-Kit
```

### 2. Configure Arduino IDE

Install ESP32 board support through Arduino IDE Boards Manager.

Use the project-documented ESP32 board package version:

```text
ESP32 Arduino Core: 2.0.11
```

Install:

- WebSockets by Markus Sattler.
- ArduinoJson by Benoit Blanchon (version 7.x).
- ESP32Servo library supplied with the project.

### 3. Configure the Main ESP32

Open:

```text
FIRMWARE/iris_main/iris_main.ino
```

Select:

```text
Board: ESP32 Dev Module
```

Configure the serial port and upload the firmware.

### 4. Configure the ESP32-CAM

Open:

```text
FIRMWARE/iris_cam/iris_cam.ino
```

Select:

```text
Board: AI Thinker ESP32-CAM
Partition Scheme: Huge APP (3MB No OTA/1MB SPIFFS)
```

Configure the camera's serial port and upload the firmware.

Ensure that the camera and main ESP32 use matching Wi-Fi credentials.

### 5. Configure Python Dependencies

```bash
cd EXTRAS
python -m pip install -r tools/requirements.txt
```

The project requires:

- `opencv-python`
- `numpy`

### 6. Connect to the Vehicle

1. Power on the robotic vehicle.
2. Connect your laptop or mobile device to the `IRIS-CV1` Wi-Fi network.
3. Open a browser and navigate to `http://192.168.4.1/`.
4. Wait for the dashboard and camera connection.
5. Test the vehicle's movement and hardware controls.

### 7. Enable Autonomous Navigation

On the laptop connected to the vehicle's Wi-Fi:

```bash
python EXTRAS/tools/autopilot.py
```

Keep the Python process running.

Use the dashboard to activate `LANE FOLLOW` or `PARK`.

> **Important:** Lane following and autonomous parking require the Python navigation process to be running on the connected laptop. They are not executed entirely on the ESP32.

---

## 🔧 Configuration & Customization

### Main ESP32 Configuration

File:

`FIRMWARE/iris_main/config.h`

Configurable parameters include:

- Wi-Fi credentials.
- Motor-controller communication pins.
- Motor speed limits.
- Five-gear configuration.
- Motor inversion.
- Command timeout.
- Sensor thresholds.
- Ultrasonic measurement interval.
- Camera tilt range.
- Braking distance.
- On-board autonomous mode parameters.

### Computer Vision Configuration

File:

`EXTRAS/tools/pilot.py`

Configurable parameters include:

- Forward driving speed.
- Lane-centering correction.
- Heading correction.
- Lane-loss timeout.
- Obstacle avoidance distance.
- Lateral avoidance distance.
- Parking movement speed.
- Parking alignment behaviour.

### Camera Configuration

File:

`FIRMWARE/iris_cam/iris_cam.ino`

Camera settings include:

- Image resolution.
- JPEG quality.
- Vertical image flip.
- Horizontal image mirroring.
- Camera frame configuration.

The camera also exposes HTTP endpoints for changing supported settings while running.

---

## 🛡️ Safety & Operational Considerations

IRIS-CV1 includes software-level safety mechanisms, but it should be operated in a controlled environment.

- Test motor direction with the vehicle lifted before placing it on the ground.
- Check the battery level before autonomous operation.
- Keep the vehicle away from people, pets, stairs and fragile objects.
- Use low speed during initial testing and calibration.
- Verify that the lane boundaries are visible to the camera.
- Ensure the parking space is large enough for the vehicle.
- Keep the STOP control accessible during operation.
- Do not rely exclusively on visual obstacle detection or ultrasonic measurements for collision prevention.
- Disconnect power before changing motor or sensor wiring.
- Keep the original firmware backups in a safe location.

The ESP32-CAM streaming implementation supports one active video viewer at a time. The dashboard and laptop autopilot coordinate camera access through the camera's stream handover mechanism.

---

## 📖 Documentation & Supporting Resources

The repository also includes supporting documentation and project resources:

- **Setup Documentation:** Hardware configuration, firmware uploading, network setup and vehicle operation.
- **Communication Protocol:** JSON message formats, WebSocket commands, telemetry and camera endpoints.
- **Pin Mapping Documentation:** Verified hardware pin assignments and motor-controller communication details.
- **Project Guide:** Step-by-step flashing, backup, restoration and troubleshooting instructions.
- **Project Report:** Detailed project documentation.
- **Project Poster:** Visual overview of the project.
- **Assembly Video:** Robotic vehicle assembly reference.

These resources provide additional information beyond this README and should be consulted when configuring or troubleshooting the physical hardware.

---

## 📝 Learning Outcomes

Through the development of IRIS-CV1, the following concepts and skills were explored:

- Embedded systems programming using ESP32.
- Hardware-software integration.
- Wireless communication and WebSocket protocols.
- Computer vision using OpenCV.
- Image processing and visual feature detection.
- Autonomous navigation and robotic control.
- Mecanum-wheel movement and motion calculations.
- Sensor integration and telemetry.
- Python-based hardware communication.
- Real-time dashboard development.
- Autonomous parking and lane-following algorithms.
- Simulation-based testing and validation.
- Firmware configuration and hardware debugging.
- Modular software architecture.

---

## 👨‍💻 Author

<div align="center">

### Kuunal Mistry

B.Tech Student | Artificial Intelligence & Machine Learning

Interested in developing intelligent systems, robotics applications, machine learning solutions, and software projects that combine hardware and software engineering.

<br>

<a href="https://github.com/KuunalMistry">
<img src="https://img.shields.io/badge/GitHub-KuunalMistry-181717?style=for-the-badge&logo=github&logoColor=white"/>
</a>

<a href="https://www.linkedin.com/in/kuunal-mistry/">
<img src="https://img.shields.io/badge/LinkedIn-Kuunal%20Mistry-0A66C2?style=for-the-badge&logo=linkedin&logoColor=white"/>
</a>

</div>

---

<div align="center">

**IRIS-CV1 — Intelligent Robotics Through Computer Vision & Embedded Systems**

*Combining perception, control, and autonomous movement.*

</div>
