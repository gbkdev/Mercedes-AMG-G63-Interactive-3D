Mercedes-AMG G 63 – Interactive Drivable 3D Model
Project Overview

This project is an interactive 3D simulation of the Mercedes-AMG G 63 (W463A) developed using C++, OpenGL, and FreeGLUT.

The application features a detailed black G-Wagon model inside a virtual concrete garage. Users can drive the vehicle, control its doors and hood, change paint colours, operate the lights, and explore the model using an interactive camera.

The project demonstrates 3D modelling, computer graphics, animation, lighting, transformations, and keyboard interaction using OpenGL.

Technologies Used
Programming Language: C++
Graphics API: OpenGL
Window and Input Management: FreeGLUT
Graphics Utility Library: GLU
Development Environment: Code::Blocks / Visual Studio Code
Compiler: GCC (MinGW-w64 on Windows)
Main Features
1. 3D Vehicle Model
Detailed Mercedes-AMG G 63 body design.
Glossy Obsidian Black paint.
AMG front grille and Mercedes-Benz emblem.
Detailed wheels with AMG-style rims.
Front and rear bumpers.
Tinted windows and side mirrors.
V8 Biturbo engine bay.
2. Interactive Driving
Forward and reverse movement.
Smooth acceleration and deceleration.
Front-wheel steering.
Animated rotating wheels.
Brake and vehicle position reset.
Smooth vehicle turning.
3. Animated Vehicle Components
Open and close front doors.
Open and close the hood.
Open and close the rear cargo door.
Animated spare tire cover.
Open or close all components simultaneously.
4. Lighting System
Headlight control.
Rear tail light control.
Hazard indicator lights.
Animated blinking indicators.
5. Paint Customization

The vehicle supports seven paint colours:

Obsidian Black
Polar White
Selenite Grey
Manufaktur Olive Green
Monza Grey Magno
China Blue
Hyacinth Red

Press C to cycle through the available colours.

6. Interactive Camera
Multiple preset camera angles.
Mouse-based camera rotation.
Keyboard-based camera movement.
Zoom in and zoom out.
Automatic camera rotation.
Smooth camera interaction.
7. Garage Environment
Large concrete floor.
Parking garage grid markings.
Vehicle shadow.
Simulated glossy floor reflections.
Multiple lighting sources.
System Requirements
Windows 10/11 or Linux.
C++ compiler (GCC).
OpenGL support.
FreeGLUT library.
GLU library.
Code::Blocks or Visual Studio Code.
Installation and Setup
Windows (MinGW / Code::Blocks)
Install Code::Blocks with a MinGW compiler or install MinGW-w64 separately.
Download and install the FreeGLUT development package.
Copy the FreeGLUT header files into the MinGW include directory.
Copy the FreeGLUT library files into the MinGW lib directory.
Make sure freeglut.dll is accessible through your project directory or Windows PATH.
Create a C++ project.
Add the source code to main.cpp.
Configure the linker libraries.
Required Linker Libraries

Add the following libraries to your linker settings:

text
freeglut
opengl32
glu32
winmm
gdi32

Linux

Install the required development packages:

bash
sudo apt update
sudo apt install build-essential freeglut3-dev


Compile the project:

bash
g++ main.cpp -o MercedesG63 -lglut -lGLU -lGL


Run:

bash
./MercedesG63

Windows (MinGW Terminal)

Compile:

bash
g++ main.cpp -o MercedesG63.exe -lfreeglut -lopengl32 -lglu32 -lwinmm -lgdi32


Run:

bash
.\MercedesG63.exe

Keyboard Controls
Key	Function
W	Drive forward
S	Reverse
A	Steer left
D	Steer right
B	Brake / stop
G	Reset vehicle position
F	Open / close front doors
H	Open / close hood
T	Open / close rear cargo door
O	Open / close all doors and hood
L	Toggle headlights and tail lights
E	Toggle hazard lights
C	Change vehicle paint colour
1	Default camera
2	Front camera
3	Left-side camera
4	Right-side camera
5	Top camera
6	Alternative camera
R	Reset camera
SPACE	Toggle automatic camera rotation
Arrow Keys	Rotate camera
Mouse Drag	Orbit camera
Mouse Scroll	Zoom in / out
+ / -	Zoom in / out
ESC	Exit application
How to Run the Project
Open Code::Blocks or Visual Studio Code.
Open the project source file main.cpp.
Ensure FreeGLUT and OpenGL are properly configured.
Compile the source code.
Run the generated executable.
Use the keyboard and mouse to interact with the vehicle.
Project Structure
text
Mercedes-AMG-G63/
│
├── main.cpp
├── README.md
│
└── freeglut.dll       (Windows, if required)

Graphics Concepts Demonstrated

This project demonstrates several important computer graphics concepts:

3D geometric modelling.
Translation, rotation, and scaling transformations.
Hierarchical modelling.
OpenGL lighting and materials.
Surface reflections and texture mapping.
Keyboard and mouse event handling.
Animation using timer callbacks.
Camera positioning and projection.
Basic vehicle movement and steering simulation.
Troubleshooting

1. Cannot find GL/glut.h

Make sure FreeGLUT development headers are installed and the compiler can find the include directory.

2. Undefined reference to GLUT functions

Check that the FreeGLUT library is correctly installed and linked.

3. Missing freeglut.dll

Place the correct architecture version of freeglut.dll beside the executable or add its directory to Windows PATH.

4. OpenGL window does not open

Check your graphics driver and OpenGL support.

5. Program compiles but does not run

Verify that all required DLL files are available and that the compiler and library architectures match.

Conclusion

The Mercedes-AMG G 63 Interactive 3D Model is a computer graphics project that combines 3D vehicle modelling, animation, lighting, camera control, and interactive driving.

It provides an interactive environment where users can explore a virtual G-Wagon, control its movement, customize its appearance, and operate its animated components.

Project Name: Mercedes-AMG G 63 Interactive 3D Simulation

Language: C++

Graphics Library: OpenGL / FreeGLUT

Project Type: Interactive 3D Computer Graphics Application