In order to run the website, you must first have the ESP32 library on Arduino Uno. Go to File at the top left, click Examples, go down to like Examples for ESP32 Dev Module, ESP32, Camera, then Camera Web Server. This should open up a few tabs with Camera_module.ino being the main one. In the board_config.h file, make sure the AI_THINKER model is defined. Copy, paste, and replace the files Camera_module.ino, app_httpd.cpp, and camera_index.h from this repository to the files open on your computer. This is what hosts the updated ESP32-CAM website with motor controls, but with currently no way to connect to it through Wi-Fi or connect it to the motors. 

Then, on the main ESP32 board with the connections to the motor, flash the Main_module.ino file by copy and pasting that onto a new sketch. This is what hosts the Wi-Fi and connects to the motor controls. 

To connect to the website, you must be on the A-SALT-TANK-1 Wi-Fi, who's password is [REDACTED]. You must then connect to the IP address of the ESP32-CAM, which changes from http://192.168.4.2/ to http://192.168.4.3/.

You should be connected after this! Yay!

# A-Salt Tanks
https://cad.onshape.com/documents/a97ff8b6f60873f09e4a0224/w/6a67e0278143d8756b07ca7e/e/c637c2478e790da6599d4ba9?renderMode=0&uiState=6ad78d4bf202f226e7c4a667
