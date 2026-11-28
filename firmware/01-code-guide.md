HOW TO USE THE CODE

1. Download the car.ino file.
2. Open arduino IDE and open your car.ino that you downloaded.
3. Save the file and it automatically create a folder with the sketch name.
4. Then download the following files:
    - camera_stream.cpp    (MJPEG stream on port 81)
    - stream_server.h      (shared stream constants + prototype)
    - index_html.h         (controller page in PROGMEM)
   and place them in that sketch folder.
5. Once the correct 4 files are in one folder you can uploud the car.ino file in the arduino IDE to the ESP-CAM module.
6. Once the code is uplouded, you can open the address: http://192.168.4.1/
   Or you can download the controller.html on your device and open it in a browser.
7. Be sure that you are connected to the car's network before opening the web controller.
8. Once you open the web controller, press start and you are good to go.
