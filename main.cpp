#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Shader.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "Texture.h"

struct Vertex {
	glm::vec2 pos;
	glm::vec2 uv;
};


void process_input(GLFWwindow* window);

std::vector<glm::vec2> loadControlPoints(const char* path)
{
	std::vector<glm::vec2> points;
	std::ifstream file(path);
	if (!file.is_open())
	{
		std::cout << "Failed to open control points file: " << path << std::endl;
		return points;
	}
	std::string line;
	while (std::getline(file, line))
	{
		if (line.empty())
			continue;
		size_t comma = line.find(',');
		if (comma == std::string::npos)
			continue;
		float x = std::stof(line.substr(0, comma));
		float y = std::stof(line.substr(comma + 1));
		points.push_back({ x, y });
	}
	std::cout << "Loaded " << points.size() << " control points from " << path << std::endl;
	return points;
}

glm::vec2 getSplinePoint(glm::vec2& a, glm::vec2& b, glm::vec2& c, glm::vec2& d, float t)
{
	float t2 = t * t;
	float t3 = t2 * t;

	return (a * t3) + (b * t2) + (c * t) + d;
}

glm::vec2 getTangent(glm::vec2& a, glm::vec2& b, glm::vec2& c, float t)
{
	float t2 = t * t;
	return (3.0f * a * t2) + (2.0f * b * t) + c;
}

void calculateCoefficients(glm::vec2& a, glm::vec2& b, glm::vec2& c, glm::vec2& d, glm::vec2& p0, glm::vec2& p1, glm::vec2& p2, glm::vec2& p3)
{
	a = 0.5f * (-p0 + (3.0f * p1) - (3.0f * p2) + p3);
	b = 0.5f * ((2.0f * p0) - (5.0f * p1) + (4.0f * p2) - p3);
	c = 0.5f * (-p0 + p2);
	d = p1;
}


int main()
{
	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	GLFWwindow* window = glfwCreateWindow(800, 600, "Catmull-Rom Spline", NULL, NULL);
	if (window == NULL)
	{
		std::cout << "Failed to create GLFW Window" << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
	{
		std::cout << "Failed to initialize GLAD" << std::endl;
		return -1;
	}

	glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

	std::vector<glm::vec2> control_points = loadControlPoints("control_points.txt");

	float width = 1.0f;

	int numSegments = 7;

	//decide if want to use texture or not
	bool useTexture = false;

	int n = (int)control_points.size();

	std::vector<Vertex> renderPoints;
	// Calculate exact capacity to prevent memory reallocations
	int verticesPerStep = (width <= 0.001f) ? 1 : 2;
	size_t totalVertices = (n - 1) * (numSegments + 1) * verticesPerStep;

	renderPoints.reserve(totalVertices);

	glm::vec2 a;
	glm::vec2 b;
	glm::vec2 c;
	glm::vec2 d;

	float accumulatedLength = 0.0f;
	float textureScale = 0.5f; // Adjust this to make the texture tile faster or slower
	glm::vec2 lastPos = control_points[0]; // Initialize to the start of the spline

	for (int i = 0; i < n - 1; i++)
	{
		glm::vec2 p0 = (i == 0) ? control_points[0] : control_points[i - 1];
		glm::vec2 p1 = control_points[i];
		glm::vec2 p2 = control_points[i + 1];
		glm::vec2 p3 = (i + 2 >= n) ? control_points[n - 1] : control_points[i + 2];

		calculateCoefficients(a, b, c, d, p0, p1, p2, p3); // calculate coefficients once per iteration of points

		for (int j = 0; j <= numSegments; j++)
		{
			float t = (float)j / numSegments;
			glm::vec2 pos = getSplinePoint(a, b, c, d, t);

			float distanceStep = glm::distance(pos, lastPos);
			accumulatedLength += distanceStep;
			lastPos = pos;

			//  The U coordinate is simply the physical distance traveled along the curve
			float u = accumulatedLength * textureScale;

			if (width <= 0.001)
				renderPoints.push_back({ pos, {u, 0.0f} });
			else
			{
				glm::vec2 tangent = getTangent(a, b, c, t);
				tangent = glm::normalize(tangent);
				glm::vec2 normal = glm::vec2(-tangent.y, tangent.x);  //rotate tangent 90 degree to get normal
				//push points along normal in parallel according to width
				renderPoints.push_back({ pos + (normal * width * 0.5f), {u, 0.0f} });
				renderPoints.push_back({ pos - (normal * width * 0.5f), {u, 1.0f} });
			}
		}
	}


	//Use aspect ratio for projection
	float aspect = 800 / 600;

	glm::mat4 proj = glm::ortho(-2.0 * aspect, 10.0 * aspect, -2.0, 10.0);


	//Opengl setup

	glClearColor(0.1f, 0.1f, 0.1f, 1.0f);

	//Catmull Rom Spline data
	unsigned int VBOSpline, VAOSpline;
	glGenBuffers(1, &VBOSpline);
	glGenVertexArrays(1, &VAOSpline);
	glBindVertexArray(VAOSpline);
	glBindBuffer(GL_ARRAY_BUFFER, VBOSpline);
	glBufferData(GL_ARRAY_BUFFER, renderPoints.size() * sizeof(Vertex), &renderPoints[0], GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)sizeof(glm::vec2));

	//Control point data for visualization
	unsigned int VBOCP, VAOCP;
	glGenBuffers(1, &VBOCP);
	glGenVertexArrays(1, &VAOCP);
	glBindVertexArray(VAOCP);
	glBindBuffer(GL_ARRAY_BUFFER, VBOCP);
	glBufferData(GL_ARRAY_BUFFER, control_points.size() * sizeof(glm::vec2), &control_points[0], GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec2), (void*)0);

	Shader shader("shader.vert", "shader.frag");
	shader.use();
	shader.setMat4("projection", proj);

	if (useTexture)
	{
		unsigned int texture = loadTexture("matrix.jpg");
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texture);
		shader.setInt("texture1", 0);
		shader.setBool("useTexture", true);
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	}
	else
	{
		glPolygonMode(GL_FRONT_AND_BACK, GL_LINES);
	}


	//Render loop
	while (!glfwWindowShouldClose(window))
	{
		glClear(GL_COLOR_BUFFER_BIT);

		shader.setVec4("color", 1.0f, 1.0f, 1.0f, 1.0f);
		glBindVertexArray(VAOSpline);

		if (width <= 0.001)
			glDrawArrays(GL_LINE_STRIP, 0, renderPoints.size());
		else
			glDrawArrays(GL_TRIANGLE_STRIP, 0, renderPoints.size());

		shader.setVec4("color", 1.0f, 0.0f, 0.0f, 1.0f);
		glPointSize(8.0f);
		glBindVertexArray(VAOCP);
		glDrawArrays(GL_POINTS, 0, (GLsizei)control_points.size());
		process_input(window);
		glfwPollEvents();
		glfwSwapBuffers(window);
	}

	glfwTerminate();
	return 0;
}

void process_input(GLFWwindow* window)
{
	if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
		glfwSetWindowShouldClose(window, true);
}
