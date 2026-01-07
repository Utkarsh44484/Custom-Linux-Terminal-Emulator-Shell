ackage Needed: 

1.
#For all the X11 windowing libraries

sudo apt install libx11-dev

2.
# Install the basic fonts  

sudo apt install xfonts-base


To Run:

g++ main.cpp parser.cpp executor.cpp multiwatch.cpp gui.cpp history.cpp autocomplete.cpp -o myterm -lX11

./myterm