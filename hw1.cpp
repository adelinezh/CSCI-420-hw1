/*
  CSCI 420 Computer Graphics, Computer Science, USC
  Assignment 1: Height Fields with Shaders.
  C/C++ starter code

  Student username: adelinez
*/

#include "openGLHeader.h"
#include "glutHeader.h"
#include "openGLMatrix.h"
#include "imageIO.h"
#include "pipelineProgram.h"
#include "vbo.h"
#include "vao.h"
#include <chrono>
#include <cmath>

#include <iostream>
#include <cstring>
#include <memory>

#if defined(WIN32) || defined(_WIN32)
  #ifdef _DEBUG
    #pragma comment(lib, "glew32d.lib")
  #else
    #pragma comment(lib, "glew32.lib")
  #endif
#endif

#if defined(WIN32) || defined(_WIN32)
  char shaderBasePath[1024] = SHADER_BASE_PATH;
#else
  char shaderBasePath[1024] = "../openGLHelper";
#endif

using namespace std;

int mousePos[2]; // x,y screen coordinates of the current mouse position

int leftMouseButton = 0; // 1 if pressed, 0 if not 
int middleMouseButton = 0; // 1 if pressed, 0 if not
int rightMouseButton = 0; // 1 if pressed, 0 if not

typedef enum { ROTATE, TRANSLATE, SCALE } CONTROL_STATE;
CONTROL_STATE controlState = ROTATE;

// Transformations of the terrain.
float terrainRotate[3] = { 0.0f, 0.0f, 0.0f }; 
// terrainRotate[0] gives the rotation around x-axis (in degrees)
// terrainRotate[1] gives the rotation around y-axis (in degrees)
// terrainRotate[2] gives the rotation around z-axis (in degrees)
float terrainTranslate[3] = { 0.0f, 0.0f, 0.0f };
float terrainScale[3] = { 1.0f, 1.0f, 1.0f };
float centerX;
float centerZ;
int imageWidth;
int imageHeight;

// Width and height of the OpenGL window, in pixels.
int windowWidth = 1280;
int windowHeight = 720;
char windowTitle[512] = "CSCI 420 Homework 1";


// Number of vertices in the single triangle (starter code).
int numVertices;
int numVertLines;
int numVertTriangles;

//render modes
int renderMode = 1;

//mode 4 transformations
float y_scale = 5.0f;
float y_exponent = 1.0f;

// CSCI 420 helper classes.
OpenGLMatrix matrix;
PipelineProgram pipelineProgram;

VBO vboVertices;
VBO vboColors;
VBO vboLines;
VBO vboLineColors;
VBO vboTriangles;
VBO vboTriangleColors;

VBO vboLeft;
VBO vboRight;
VBO vboUp;
VBO vboDown;

VAO vao;
VAO vaoLines;
VAO vaoTriangles;

struct Neighbor {
  float lx, ly, lz;
  float rx, ry, rz;
  float ux, uy, uz;
  float dx, dy, dz;
};

bool recording = false;
int frameCounter = 0;
auto lastShotTime = std::chrono::steady_clock::now();
// Write a screenshot to the specified filename.
void saveScreenshot(const char * prefix)
{
  std::unique_ptr<unsigned char[]> screenshotData = std::make_unique<unsigned char[]>(windowWidth * windowHeight * 3);
  glReadPixels(0, 0, windowWidth, windowHeight, GL_RGB, GL_UNSIGNED_BYTE, screenshotData.get());

  ImageIO screenshotImg(windowWidth, windowHeight, 3, screenshotData.get());

  char filename[512];
  sprintf(filename, "%s%04d.jpg", prefix, frameCounter);
  frameCounter++;

  if (screenshotImg.save(filename, ImageIO::FORMAT_JPEG) == ImageIO::OK)
    cout << "File " << filename << " saved successfully." << endl;
  else cout << "Failed to save file " << filename << '.' << endl;
}

void idleFunc()
{
  // Do some stuff... 
  // For example, here, you can save the screenshots to disk (to make the animation).

  // Notify GLUT that it should call displayFunc.
  if (recording)
  {
    auto now = std::chrono::steady_clock::now();
    double elaspsed = std::chrono::duration<double>(now - lastShotTime).count();

    if (elaspsed >= (1.0/15.0))
    {
        saveScreenshot("frame");
        lastShotTime = now;
    }
    
  }
  glutPostRedisplay();
}

void reshapeFunc(int w, int h)
{
  glViewport(0, 0, w, h);

  // When the window has been resized, we need to re-set our projection matrix.
  matrix.SetMatrixMode(OpenGLMatrix::Projection);
  matrix.LoadIdentity();
  // You need to be careful about setting the zNear and zFar. 
  // Anything closer than zNear, or further than zFar, will be culled.
  const float zNear = 0.1f;
  const float zFar = 10000.0f;
  const float humanFieldOfView = 60.0f;
  matrix.Perspective(humanFieldOfView, 1.0f * w / h, zNear, zFar);
}

void mouseMotionDragFunc(int x, int y)
{
  // Mouse has moved, and one of the mouse buttons is pressed (dragging).

  // the change in mouse position since the last invocation of this function
  int mousePosDelta[2] = { x - mousePos[0], y - mousePos[1] };

  switch (controlState)
  {
    // translate the terrain
    case TRANSLATE:
      if (leftMouseButton)
      {
        // control x,y translation via the left mouse button
        terrainTranslate[0] += mousePosDelta[0] * 0.01f;
        terrainTranslate[1] -= mousePosDelta[1] * 0.01f;
      }
      if (middleMouseButton)
      {
        // control z translation via the middle mouse button
        terrainTranslate[2] += mousePosDelta[1] * 0.01f;
      }
      break;

    // rotate the terrain
    case ROTATE:
      if (leftMouseButton)
      {
        // control x,y rotation via the left mouse button
        terrainRotate[0] += mousePosDelta[1];
        terrainRotate[1] += mousePosDelta[0];
      }
      if (middleMouseButton)
      {
        // control z rotation via the middle mouse button
        terrainRotate[2] += mousePosDelta[1];
      }
      break;

    // scale the terrain
    case SCALE:
      if (leftMouseButton)
      {
        // control x,y scaling via the left mouse button
        terrainScale[0] *= 1.0f + mousePosDelta[0] * 0.01f;
        terrainScale[1] *= 1.0f - mousePosDelta[1] * 0.01f;
      }
      if (middleMouseButton)
      {
        // control z scaling via the middle mouse button
        terrainScale[2] *= 1.0f - mousePosDelta[1] * 0.01f;
      }
      break;
  }

  // store the new mouse position
  mousePos[0] = x;
  mousePos[1] = y;
}

void mouseMotionFunc(int x, int y)
{
  // Mouse has moved.
  // Store the new mouse position.
  mousePos[0] = x;
  mousePos[1] = y;
}

void mouseButtonFunc(int button, int state, int x, int y)
{
  // A mouse button has has been pressed or depressed.

  // Keep track of the mouse button state, in leftMouseButton, middleMouseButton, rightMouseButton variables.
  switch (button)
  {
    case GLUT_LEFT_BUTTON:
      leftMouseButton = (state == GLUT_DOWN);
    break;

    case GLUT_MIDDLE_BUTTON:
      middleMouseButton = (state == GLUT_DOWN);
    break;

    case GLUT_RIGHT_BUTTON:
      rightMouseButton = (state == GLUT_DOWN);
    break;
  }

  // Keep track of whether CTRL and SHIFT keys are pressed.
  switch (glutGetModifiers())
  {
    case GLUT_ACTIVE_SHIFT:
      controlState = SCALE;
    break;

    // If CTRL and SHIFT are not pressed, we are in rotate mode.
    default:
      controlState = ROTATE;
    break;
  }

  // Store the new mouse position.
  mousePos[0] = x;
  mousePos[1] = y;
}

void keyboardFunc(unsigned char key, int x, int y)
{
  switch (key)
  {
    case 'a':
      controlState = TRANSLATE;
    break;

    case 27: // ESC key
      exit(0); // exit the program
    break;

    case ' ':
      cout << "You pressed the spacebar." << endl;
    break;

    case 'x':
      // Take a screenshot.
      recording = !recording;
      cout << "recording toggle" << endl;
    break;

    case '1':
      renderMode = 1;
      pipelineProgram.SetUniformVariablef("mode", renderMode);
      cout << "Point render mode" << endl;
      break;

    case '2':
      renderMode = 2;
      pipelineProgram.SetUniformVariablef("mode", renderMode);
      cout << "Line render mode" << endl;
      break;

    case '3':
      renderMode = 3;
      pipelineProgram.SetUniformVariablef("mode", renderMode);
      cout << "Triangle render mode" << endl;
    break;

    case '4':
      renderMode = 4;
      pipelineProgram.SetUniformVariablef("mode", renderMode);
      cout << "Smooth shaded render mode" << endl;
    break;

    case '+':
      if (renderMode == 4)
      {
        y_scale *= 2.0f;
        pipelineProgram.SetUniformVariablef("scale", y_scale);
      cout << "Double y scale" << endl;
      }
    break;

    case '-':
      if (renderMode == 4)
      {
        y_scale *= 0.5f;
        pipelineProgram.SetUniformVariablef("scale", y_scale);
      cout << "Half y scale" << endl;
      }
    break;

    case '9':
      if (renderMode == 4)
      {
        y_exponent *= 2.0f;
        pipelineProgram.SetUniformVariablef("exponent", y_exponent);
      cout << "exponent 2" << endl;
      }
    break;

    case '0':
      if (renderMode == 4)
      {
        y_exponent *= 0.5f;
        pipelineProgram.SetUniformVariablef("exponent", y_exponent);
      cout << "exponent .5" << endl;
      }
    break;
  }
  glutPostRedisplay();
}

void displayFunc()
{
  // This function performs the actual rendering.

  // First, clear the screen.
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  // Set up the camera position, focus point, and the up vector.
  matrix.SetMatrixMode(OpenGLMatrix::ModelView);
  matrix.LoadIdentity();
  matrix.LookAt(0.0, 0.0, 5.0,
                0.0, 0.0, 0.0,
                0.0, 1.0, 0.0);

  // In here, you can do additional modeling on the object, such as performing translations, rotations and scales.
  // ...
  

    //matrix.Translate(-centerX, 0.0f, -centerZ);
    matrix.Translate(terrainTranslate[0] - centerX, terrainTranslate[1], terrainTranslate[2] - centerZ);

    matrix.Rotate(terrainRotate[0], 1.0f, 0.0f, 0.0f);
    matrix.Rotate(terrainRotate[1], 0.0f, 1.0f, 0.0f);
    matrix.Rotate(terrainRotate[2], 0.0f, 0.0f, 1.0f);

    matrix.Scale(terrainScale[0], terrainScale[1], terrainScale[2]);

    //matrix.Translate(centerX + terrainTranslate[0], terrainTranslate[1], centerZ + terrainTranslate[2]);

  // Read the current modelview and projection matrices from our helper class.
  // The matrices are only read here; nothing is actually communicated to OpenGL yet.
  float modelViewMatrix[16];
  matrix.SetMatrixMode(OpenGLMatrix::ModelView);
  matrix.GetMatrix(modelViewMatrix);

  float projectionMatrix[16];
  matrix.SetMatrixMode(OpenGLMatrix::Projection);
  matrix.GetMatrix(projectionMatrix);

  // Upload the modelview and projection matrices to the GPU. Note that these are "uniform" variables.
  // Important: these matrices must be uploaded to *all* pipeline programs used.
  // In hw1, there is only one pipeline program, but in hw2 there will be several of them.
  // In such a case, you must separately upload to *each* pipeline program.
  // Important: do not make a typo in the variable name below; otherwise, the program will malfunction.
  pipelineProgram.SetUniformVariableMatrix4fv("modelViewMatrix", GL_FALSE, modelViewMatrix);
  pipelineProgram.SetUniformVariableMatrix4fv("projectionMatrix", GL_FALSE, projectionMatrix);

  pipelineProgram.Bind();
  pipelineProgram.SetUniformVariablei("mode", renderMode);
  pipelineProgram.SetUniformVariablef("scale", y_scale);
  pipelineProgram.SetUniformVariablef("exponent", y_exponent);


  // Execute the rendering.
  // Bind the VAO that we want to render. Remember, one object = one VAO. 
  if(renderMode == 1)
  {
    vao.Bind();
    glDrawArrays(GL_POINTS, 0, numVertices); // Render the VAO, by rendering "numVertices", starting from vertex 0.
  }
  else if (renderMode == 2)
  {
    vaoLines.Bind();
    glDrawArrays(GL_LINES, 0, numVertLines);
  }
  else if (renderMode == 3)
  {
    vaoTriangles.Bind();
    glDrawArrays(GL_TRIANGLES, 0, numVertTriangles);
  }
  else if (renderMode == 4)
{
    vaoTriangles.Bind();
    glDrawArrays(GL_TRIANGLES, 0, numVertTriangles);
}

  // Swap the double-buffers.
  glutSwapBuffers();

}

//getting 4 closest points for smooth shade mode
Neighbor getNeighbors(int col, int row, const std::unique_ptr<ImageIO>& heightmapImage, int imageWidth, int imageHeight)
{
  float cx = (float)col;
  float cy = heightmapImage->getPixel(col, row, 0) / 255.0f;
  float cz = (float)row;

  Neighbor n{cx, cy, cz, cx, cy, cz, cx, cy, cz, cx, cy, cz};

  if (col > 0)
  {
    n.lx = (float)(col - 1);
    n.ly = heightmapImage->getPixel(col - 1, row, 0) / 255.0f;
    n.lz = cz;
  }
  if (col < imageWidth - 1)
  {
    n.rx = (float)(col + 1);
    n.ry = heightmapImage->getPixel(col + 1, row, 0) / 255.0f;
    n.rz = cz;
  }
  if (row > 0)
  {
    n.ux = cx;
    n.uy = heightmapImage->getPixel(col, row - 1, 0) / 255.0f;
    n.uz = (float)(row - 1);
  }
  if (row < imageHeight - 1)
  {
    n.dx = cx;
    n.dy = heightmapImage->getPixel(col, row + 1, 0) / 255.0f;
    n.dz = (float)(row + 1);
  }

  return n;
}

void initScene(int argc, char *argv[])
{
  // Load the image from a jpeg disk file into main memory.
  std::unique_ptr<ImageIO> heightmapImage = std::make_unique<ImageIO>();
  if (heightmapImage->loadJPEG(argv[1]) != ImageIO::OK)
  {
    cout << "Error reading image " << argv[1] << "." << endl;
    exit(EXIT_FAILURE);
  } 

    imageWidth = heightmapImage -> getWidth();
    imageHeight = heightmapImage -> getHeight();

    centerX = (imageWidth - 1) / 2.0f;
    centerZ = (imageHeight - 1) / 2.0f;
    

  // Set the background color.
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f); // Black color.

  // Enable z-buffering (i.e., hidden surface removal using the z-buffer algorithm).
  glEnable(GL_DEPTH_TEST);

  // Create a pipeline program. This operation must be performed BEFORE we initialize any VAOs.
  // A pipeline program contains our shaders. Different pipeline programs may contain different shaders.
  // In this homework, we only have one set of shaders, and therefore, there is only one pipeline program.
  // In hw2, we will need to shade different objects with different shaders, and therefore, we will have
  // several pipeline programs (e.g., one for the rails, one for the ground/sky, etc.).
  // Load and set up the pipeline program, including its shaders.
  if (pipelineProgram.BuildShadersFromFiles(shaderBasePath, "vertexShader.glsl", "fragmentShader.glsl") != 0)
  {
    cout << "Failed to build the pipeline program." << endl;
    throw 1;
  } 
  cout << "Successfully built the pipeline program." << endl;
    
  // Bind the pipeline program that we just created. 
  // The purpose of binding a pipeline program is to activate the shaders that it contains, i.e.,
  // any object rendered from that point on, will use those shaders.
  // When the application starts, no pipeline program is bound, which means that rendering is not set up.
  // So, at some point (such as below), we need to bind a pipeline program.
  // From that point on, exactly one pipeline program is bound at any moment of time.
  pipelineProgram.Bind();

  // Prepare the triangle position and color data for the VBO. 
  // The code below sets up a single triangle (3 vertices).
  // The triangle will be rendered using GL_TRIANGLES (in displayFunc()).

  numVertices = imageWidth * imageHeight; // This must be a global variable, so that we know how many vertices to render in glDrawArrays.

  std::unique_ptr<float[]> point_positions = std::make_unique<float[]>(numVertices * 3);
  std::unique_ptr<float[]> point_colors = std::make_unique<float[]>(numVertices * 4);

  for (int i = 0; i < numVertices; i ++)
  {
    int row = i / imageWidth;
    int col = i % imageWidth;

    float x = (float)col;
    float temp = heightmapImage -> getPixel(col, row, 0) / 255.0f;
    float y = temp;
    float z = (float)row;

    point_positions[i * 3 + 0] = x;
    point_positions[i * 3 + 1] = y;
    point_positions[i * 3 + 2] = z;

    point_colors[i * 4 + 0] = y;
    point_colors[i * 4 + 1] = y;
    point_colors[i * 4 + 2] = y;
    point_colors[i * 4 + 3] = 1.0;
  }

  numVertLines = (imageWidth - 1) * imageHeight * 2 + imageWidth * (imageHeight - 1) * 2;

  std::unique_ptr<float[]> line_positions = std::make_unique<float[]>(numVertLines * 3);
  std::unique_ptr<float[]> line_colors = std::make_unique<float[]>(numVertLines * 4);
  int i = 0;

  for (int row = 0; row < imageHeight; row ++)
  {
    for (int col = 0; col < imageWidth; col ++)
    {

        float x = (float)col;
        float temp = heightmapImage -> getPixel(col, row, 0) / 255.0f;
        float y = temp;
        float z = (float)row;

        bool hasRight = (col < imageWidth - 1);
        bool hasDown = (row < imageHeight - 1);

        if(hasRight)
        {
            float x2 = (float)(col + 1);
            float temp = heightmapImage -> getPixel(col, row, 0) / 255.0f;
            float y2 = pow(temp, y_exponent);
            float z2 = (float)row;

            line_positions[i * 3 + 0] = x;
            line_positions[i * 3 + 1] = y;
            line_positions[i * 3 + 2] = z;

            line_colors[i * 4 + 0] = y;
            line_colors[i * 4 + 1] = y;
            line_colors[i * 4 + 2] = y;
            line_colors[i * 4 + 3] = 1.0;

            i++;

            line_positions[i * 3 + 0] = x2;
            line_positions[i * 3 + 1] = y2;
            line_positions[i * 3 + 2] = z2;

            line_colors[i * 4 + 0] = y2;
            line_colors[i * 4 + 1] = y2;
            line_colors[i * 4 + 2] = y2;
            line_colors[i * 4 + 3] = 1.0f;

            i++;
        }
        if(hasDown)
        {
            float x2 = (float)(col);
            float temp = heightmapImage -> getPixel(col, row + 1, 0) / 255.0f;
            float y2 = pow(temp, y_exponent);
            float z2 = (float)(row + 1);

            line_positions[i * 3 + 0] = x;
            line_positions[i * 3 + 1] = y;
            line_positions[i * 3 + 2] = z;

            line_colors[i * 4 + 0] = y;
            line_colors[i * 4 + 1] = y;
            line_colors[i * 4 + 2] = y;
            line_colors[i * 4 + 3] = 1.0;
            i++;

            line_positions[i * 3 + 0] = x2;
            line_positions[i * 3 + 1] = y2;
            line_positions[i * 3 + 2] = z2;

            line_colors[i * 4 + 0] = y2;
            line_colors[i * 4 + 1] = y2;
            line_colors[i * 4 + 2] = y2;
            line_colors[i * 4 + 3] = 1.0f;
            i++;
        }
      }
  }

  //triangles
  numVertTriangles = (imageWidth - 1) * (imageHeight - 1) * 6;
  i = 0;

  std::unique_ptr<float[]> triangle_positions = std::make_unique<float[]>(numVertTriangles * 3);
  std::unique_ptr<float[]> triangle_colors = std::make_unique<float[]>(numVertTriangles * 4);
  std::unique_ptr<float[]> left_position = std::make_unique<float[]>(numVertTriangles * 3);
  std::unique_ptr<float[]> right_position = std::make_unique<float[]>(numVertTriangles * 3);
  std::unique_ptr<float[]> up_position = std::make_unique<float[]>(numVertTriangles * 3);
  std::unique_ptr<float[]> down_position = std::make_unique<float[]>(numVertTriangles * 3);
  i = 0;


  for (int row = 0; row < imageHeight - 1; row ++)
  {
    for (int col = 0; col < imageWidth - 1; col ++)
    {
        //building the quad
        float x0 = (float)col;
        float y0 = heightmapImage -> getPixel(col, row, 0) / 255.0f;
        float z0 = (float)row;

        float x1 = (float)col + 1;
        float y1 = heightmapImage -> getPixel(col + 1, row, 0) / 255.0f;
        float z1 = (float)row;

        float x2 = (float)col;
        float y2 = heightmapImage -> getPixel(col, row + 1, 0) / 255.0f ;
        float z2 = (float)(row + 1);

        float x3 = (float)(col + 1);
        float y3 = heightmapImage -> getPixel(col + 1, row + 1, 0) / 255.0f ;
        float z3 = (float)(row + 1);

        triangle_positions[i * 3 + 0] = x0;
        triangle_positions[i * 3 + 1] = y0;
        triangle_positions[i * 3 + 2] = z0;

        Neighbor n0 = getNeighbors(col, row, heightmapImage, imageWidth, imageHeight);
        left_position[i * 3 + 0] = n0.lx;
        left_position[i * 3 + 1] = n0.ly;
        left_position[i * 3 + 2] = n0.lz;

        right_position[i * 3 + 0] = n0.rx;
        right_position[i *3 + 1] = n0.ry;
        right_position[i * 3 + 2] = n0.rz;

        up_position[i * 3 + 0] = n0.ux;
        up_position[i * 3 + 1] = n0.uy;
        up_position[i * 3 + 2] = n0.uz;

        down_position[i * 3 + 0] = n0.dx;
        down_position[i * 3 + 1] = n0.dy;
        down_position[i * 3 + 2] = n0.dz;

        triangle_colors[i * 4 + 0] = y0;
        triangle_colors[i * 4 + 1] = y0;
        triangle_colors[i * 4 + 2] = y0;
        triangle_colors[i * 4 + 3] = 1.0f;
        i ++;

        triangle_positions[i * 3 + 0] = x1;
        triangle_positions[i * 3 + 1] = y1;
        triangle_positions[i * 3 + 2] = z1;

        n0 = getNeighbors(col + 1, row, heightmapImage, imageWidth, imageHeight);
        left_position[i * 3 + 0] = n0.lx;
        left_position[i * 3 + 1] = n0.ly;
        left_position[i * 3 + 2] = n0.lz;

        right_position[i * 3 + 0] = n0.rx;
        right_position[i *3 + 1] = n0.ry;
        right_position[i * 3 + 2] = n0.rz;

        up_position[i * 3 + 0] = n0.ux;
        up_position[i * 3 + 1] = n0.uy;
        up_position[i * 3 + 2] = n0.uz;

        down_position[i * 3 + 0] = n0.dx;
        down_position[i * 3 + 1] = n0.dy;
        down_position[i * 3 + 2] = n0.dz;

        triangle_colors[i * 4 + 0] = y1;
        triangle_colors[i * 4 + 1] = y1;
        triangle_colors[i * 4 + 2] = y1;
        triangle_colors[i * 4 + 3] = 1.0f;
        i ++;

        triangle_positions[i * 3 + 0] = x2;
        triangle_positions[i * 3 + 1] = y2;
        triangle_positions[i * 3 + 2] = z2;

        n0 = getNeighbors(col, row + 1, heightmapImage, imageWidth, imageHeight);
        left_position[i * 3 + 0] = n0.lx;
        left_position[i * 3 + 1] = n0.ly;
        left_position[i * 3 + 2] = n0.lz;

        right_position[i * 3 + 0] = n0.rx;
        right_position[i *3 + 1] = n0.ry;
        right_position[i * 3 + 2] = n0.rz;

        up_position[i * 3 + 0] = n0.ux;
        up_position[i * 3 + 1] = n0.uy;
        up_position[i * 3 + 2] = n0.uz;

        down_position[i * 3 + 0] = n0.dx;
        down_position[i * 3 + 1] = n0.dy;
        down_position[i * 3 + 2] = n0.dz;

        triangle_colors[i * 4 + 0] = y2;
        triangle_colors[i * 4 + 1] = y2;
        triangle_colors[i * 4 + 2] = y2;
        triangle_colors[i * 4 + 3] = 1.0f;
        i ++;

        //triangle 2
        triangle_positions[i * 3 + 0] = x1;
        triangle_positions[i * 3 + 1] = y1;
        triangle_positions[i * 3 + 2] = z1;

        n0 = getNeighbors(col + 1, row, heightmapImage, imageWidth, imageHeight);
        left_position[i * 3 + 0] = n0.lx;
        left_position[i * 3 + 1] = n0.ly;
        left_position[i * 3 + 2] = n0.lz;

        right_position[i * 3 + 0] = n0.rx;
        right_position[i *3 + 1] = n0.ry;
        right_position[i * 3 + 2] = n0.rz;

        up_position[i * 3 + 0] = n0.ux;
        up_position[i * 3 + 1] = n0.uy;
        up_position[i * 3 + 2] = n0.uz;

        down_position[i * 3 + 0] = n0.dx;
        down_position[i * 3 + 1] = n0.dy;
        down_position[i * 3 + 2] = n0.dz;

        triangle_colors[i * 4 + 0] = y1;
        triangle_colors[i * 4 + 1] = y1;
        triangle_colors[i * 4 + 2] = y1;
        triangle_colors[i * 4 + 3] = 1.0f;
        i ++;

        triangle_positions[i * 3 + 0] = x3;
        triangle_positions[i * 3 + 1] = y3;
        triangle_positions[i * 3 + 2] = z3;

        n0 = getNeighbors(col + 1, row + 1, heightmapImage, imageWidth, imageHeight);
        left_position[i * 3 + 0] = n0.lx;
        left_position[i * 3 + 1] = n0.ly;
        left_position[i * 3 + 2] = n0.lz;

        right_position[i * 3 + 0] = n0.rx;
        right_position[i *3 + 1] = n0.ry;
        right_position[i * 3 + 2] = n0.rz;

        up_position[i * 3 + 0] = n0.ux;
        up_position[i * 3 + 1] = n0.uy;
        up_position[i * 3 + 2] = n0.uz;

        down_position[i * 3 + 0] = n0.dx;
        down_position[i * 3 + 1] = n0.dy;
        down_position[i * 3 + 2] = n0.dz;

        triangle_colors[i * 4 + 0] = y3;
        triangle_colors[i * 4 + 1] = y3;
        triangle_colors[i * 4 + 2] = y3;
        triangle_colors[i * 4 + 3] = 1.0f;
        i ++;

        triangle_positions[i * 3 + 0] = x2;
        triangle_positions[i * 3 + 1] = y2;
        triangle_positions[i * 3 + 2] = z2;

        n0 = getNeighbors(col, row + 1, heightmapImage, imageWidth, imageHeight);
        left_position[i * 3 + 0] = n0.lx;
        left_position[i * 3 + 1] = n0.ly;
        left_position[i * 3 + 2] = n0.lz;

        right_position[i * 3 + 0] = n0.rx;
        right_position[i *3 + 1] = n0.ry;
        right_position[i * 3 + 2] = n0.rz;

        up_position[i * 3 + 0] = n0.ux;
        up_position[i * 3 + 1] = n0.uy;
        up_position[i * 3 + 2] = n0.uz;

        down_position[i * 3 + 0] = n0.dx;
        down_position[i * 3 + 1] = n0.dy;
        down_position[i * 3 + 2] = n0.dz;
      
        triangle_colors[i * 4 + 0] = y2;
        triangle_colors[i * 4 + 1] = y2;
        triangle_colors[i * 4 + 2] = y2;
        triangle_colors[i * 4 + 3] = 1.0f;
        i++;
    }
  }
  // Create the VBOs. 
  // We make a separate VBO for vertices and colors. 
  // This operation must be performed BEFORE we initialize any VAOs.
  vboVertices.Gen(numVertices, 3, point_positions.get(), GL_STATIC_DRAW); // 3 values per position
  vboColors.Gen(numVertices, 4, point_colors.get(), GL_STATIC_DRAW); // 4 values per color

  vboLines.Gen(numVertLines, 3, line_positions.get(), GL_STATIC_DRAW); // 3 values per position
  vboLineColors.Gen(numVertLines, 4, line_colors.get(), GL_STATIC_DRAW); // 4 values per color

  vboTriangles.Gen(numVertTriangles, 3, triangle_positions.get(), GL_STATIC_DRAW); // 3 values per position
  vboTriangleColors.Gen(numVertTriangles, 4, triangle_colors.get(), GL_STATIC_DRAW); // 4 values per color

  vboLeft.Gen(numVertTriangles, 3, left_position.get(), GL_STATIC_DRAW);
  vboRight.Gen(numVertTriangles, 3, right_position.get(), GL_STATIC_DRAW);
  vboUp.Gen(numVertTriangles, 3, up_position.get(), GL_STATIC_DRAW);
  vboDown.Gen(numVertTriangles, 3, down_position.get(), GL_STATIC_DRAW);

  // Create the VAOs. There is a single VAO in this example.
  // Important: this code must be executed AFTER we created our pipeline program, and AFTER we set up our VBOs.
  // A VAO contains the geometry for a single object. There should be one VAO per object.
  // In this homework, "geometry" means vertex positions and colors. In homework 2, it will also include
  // vertex normal and vertex texture coordinates for texture mapping.

  // Set up the relationship between the "position" shader variable and the VAO.
  // Important: any typo in the shader variable name will lead to malfunction.
 
  // Set up the relationship between the "color" shader variable and the VAO.
  // Important: any typo in the shader variable name will lead to malfunction.

  //points VAO
  vao.Gen();
  vao.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboVertices, "position");
  vao.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboColors, "color");

  //lines VAO
  vaoLines.Gen();
  vaoLines.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboLines, "position");
  vaoLines.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboLineColors, "color");

  //triangles VAO
  vaoTriangles.Gen();
  vaoTriangles.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboTriangles, "position");
  vaoTriangles.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboTriangleColors, "color");

  //smooth shade
  vaoTriangles.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboLeft, "leftPosition");
  vaoTriangles.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboRight, "rightPosition");
  vaoTriangles.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboUp, "upPosition");
  vaoTriangles.ConnectPipelineProgramAndVBOAndShaderVariable(&pipelineProgram, &vboDown, "downPosition");

  // Check for any OpenGL errors.
  std::cout << "GL error status is: " << glGetError() << std::endl;
}

int main(int argc, char *argv[])
{
  if (argc != 2)
  {
    cout << "The arguments are incorrect." << endl;
    cout << "usage: ./hw1 <heightmap file>" << endl;
    exit(EXIT_FAILURE);
  }

  cout << "Initializing GLUT..." << endl;
  glutInit(&argc,argv);

  cout << "Initializing OpenGL..." << endl;

  #ifdef __APPLE__
    glutInitDisplayMode(GLUT_3_2_CORE_PROFILE | GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_STENCIL);
  #else
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_STENCIL);
  #endif

  glutInitWindowSize(windowWidth, windowHeight);
  glutInitWindowPosition(0, 0);  
  glutCreateWindow(windowTitle);

  cout << "OpenGL Version: " << glGetString(GL_VERSION) << endl;
  cout << "OpenGL Renderer: " << glGetString(GL_RENDERER) << endl;
  cout << "Shading Language Version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << endl;

  #ifdef __APPLE__
    // This is needed on recent Mac OS X versions to correctly display the window.
    glutReshapeWindow(windowWidth - 1, windowHeight - 1);
  #endif

  // Tells GLUT to use a particular display function to redraw.
  glutDisplayFunc(displayFunc);
  // Perform animation inside idleFunc.
  glutIdleFunc(idleFunc);
  // callback for mouse drags
  glutMotionFunc(mouseMotionDragFunc);
  // callback for idle mouse movement
  glutPassiveMotionFunc(mouseMotionFunc);
  // callback for mouse button changes
  glutMouseFunc(mouseButtonFunc);
  // callback for resizing the window
  glutReshapeFunc(reshapeFunc);
  // callback for pressing the keys on the keyboard
  glutKeyboardFunc(keyboardFunc);

  // init glew
  #ifdef __APPLE__
    // nothing is needed on Apple
  #else
    // Windows, Linux
    GLint result = glewInit();
    if (result != GLEW_OK)
    {
      cout << "error: " << glewGetErrorString(result) << endl;
      exit(EXIT_FAILURE);
    }
  #endif

  // Perform the initialization.
  initScene(argc, argv);

  // Sink forever into the GLUT loop.
  glutMainLoop();
}

