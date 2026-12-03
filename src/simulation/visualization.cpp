#include "visualization.h"
#include "physics_engine.h"
#include "firmware_interface.h"
#include "mavlink_interface.h"
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QFont>
#include <QColor>
#include <QScrollArea>
#include <cmath>
#include <algorithm>

namespace picolab {
namespace simulation {

// ============================================================================
// Attitude Indicator Implementation
// ============================================================================

AttitudeIndicator::AttitudeIndicator(QWidget* parent)
    : QOpenGLWidget(parent) {
    setMinimumSize(200, 200);
}

AttitudeIndicator::~AttitudeIndicator() {
    makeCurrent();
    delete m_program;
    doneCurrent();
}

void AttitudeIndicator::setOrientation(const QQuaternion& orientation) {
    m_orientation = orientation;
    // Extract roll and pitch from quaternion
    QVector3D euler = orientation.toEulerAngles();
    m_roll = euler.x();   // roll (X rotation)
    m_pitch = euler.y();  // pitch (Y rotation)
    update();
}

void AttitudeIndicator::setRollPitch(float roll, float pitch) {
    m_roll = roll;
    m_pitch = pitch;
    update();
}

void AttitudeIndicator::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    createShaders();
    createGeometry();
}

void AttitudeIndicator::createShaders() {
    m_program = new QOpenGLShaderProgram(this);
    m_program->addShaderFromSourceCode(QOpenGLShader::Vertex,
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec4 aColor;\n"
        "uniform mat4 uProjection;\n"
        "uniform mat4 uModel;\n"
        "out vec4 vColor;\n"
        "void main() {\n"
        "    gl_Position = uProjection * uModel * vec4(aPos, 1.0);\n"
        "    vColor = aColor;\n"
        "}\n");
    m_program->addShaderFromSourceCode(QOpenGLShader::Fragment,
        "#version 330 core\n"
        "in vec4 vColor;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    FragColor = vColor;\n"
        "}\n");
    m_program->link();
}

void AttitudeIndicator::createGeometry() {
    m_vao.create();
    m_vao.bind();
    m_vbo.create();
    m_vbo.bind();
    m_vao.release();
    m_vbo.release();
}

void AttitudeIndicator::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
    float aspect = float(w) / float(h);
    m_projection.setToIdentity();
    m_projection.ortho(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
}

void AttitudeIndicator::paintGL() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_program->bind();
    m_program->setUniformValue("uProjection", m_projection);

    drawHorizon();
    drawAircraftSymbol();
    drawRollScale();

    m_program->release();
}

void AttitudeIndicator::drawHorizon() {
    // Sky (blue) - top half
    QVector<float> skyVertices;
    const QColor skyColor = QColor::fromRgbF(0.2f, 0.4f, 0.8f, 1.0f);
    for (int i = 0; i <= 32; ++i) {
        float angle = M_PI * float(i) / 32.0f;
        float x = cos(angle);
        float y = sin(angle);
        skyVertices << x << y << 0.0f << skyColor.redF() << skyColor.greenF() << skyColor.blueF() << skyColor.alphaF();
    }
    // Add center
    skyVertices << 0.0f << 0.0f << 0.0f << skyColor.redF() << skyColor.greenF() << skyColor.blueF() << skyColor.alphaF();

    // Ground (brown) - bottom half
    QVector<float> groundVertices;
    const QColor groundColor = QColor::fromRgbF(0.4f, 0.3f, 0.2f, 1.0f);
    for (int i = 32; i <= 64; ++i) {
        float angle = M_PI * float(i) / 32.0f;
        float x = cos(angle);
        float y = sin(angle);
        groundVertices << x << y << 0.0f << groundColor.redF() << groundColor.greenF() << groundColor.blueF() << groundColor.alphaF();
    }
    groundVertices << 0.0f << 0.0f << 0.0f << groundColor.redF() << groundColor.greenF() << groundColor.blueF() << groundColor.alphaF();

    // Apply roll rotation
    QMatrix4x4 model;
    model.rotate(-m_roll, 0, 0, 1);
    model.rotate(-m_pitch, 1, 0, 0);
    m_program->setUniformValue("uModel", model);

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(skyVertices.constData(), skyVertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_TRIANGLE_FAN, 0, 34);

    m_vbo.allocate(groundVertices.constData(), groundVertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_TRIANGLE_FAN, 0, 34);

    m_vbo.release();
    m_vao.release();
}

void AttitudeIndicator::drawAircraftSymbol() {
    // Fixed aircraft symbol (doesn't rotate with horizon)
    QVector<float> vertices;
    const QColor color = QColor::fromRgbF(1.0f, 1.0f, 1.0f, 1.0f);

    // Fuselage
    vertices << -0.02f << -0.15f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    vertices <<  0.02f << -0.15f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    vertices <<  0.02f <<  0.15f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    vertices << -0.02f <<  0.15f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();

    // Wings
    vertices << -0.4f << -0.02f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    vertices << -0.4f <<  0.02f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    vertices <<  0.4f <<  0.02f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    vertices <<  0.4f << -0.02f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();

    QMatrix4x4 model;
    model.setToIdentity();
    m_program->setUniformValue("uModel", model);

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glDrawArrays(GL_TRIANGLE_FAN, 4, 4);

    m_vbo.release();
    m_vao.release();
}

void AttitudeIndicator::drawRollScale() {
    // Roll angle scale at top
    QVector<float> vertices;
    const QColor color = QColor::fromRgbF(1.0f, 1.0f, 1.0f, 0.7f);

    for (int i = -180; i <= 180; i += 10) {
        float angle = i * M_PI / 180.0f;
        float x1 = 0.85f * sin(angle);
        float y1 = -0.85f * cos(angle);
        float x2 = 0.95f * sin(angle);
        float y2 = -0.95f * cos(angle);

        float thickness = (i % 30 == 0) ? 0.015f : 0.008f;
        vertices << x1 << y1 << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
        vertices << x2 << y2 << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    }

    // Triangle pointer at top
    const QColor ptrColor = QColor::fromRgbF(1.0f, 0.2f, 0.2f, 1.0f);
    vertices << -0.02f << -0.98f << 0.0f << ptrColor.redF() << ptrColor.greenF() << ptrColor.blueF() << ptrColor.alphaF();
    vertices <<  0.02f << -0.98f << 0.0f << ptrColor.redF() << ptrColor.greenF() << ptrColor.blueF() << ptrColor.alphaF();
    vertices <<  0.0f  << -1.05f << 0.0f << ptrColor.redF() << ptrColor.greenF() << ptrColor.blueF() << ptrColor.alphaF();

    QMatrix4x4 model;
    model.rotate(-m_roll, 0, 0, 1);
    m_program->setUniformValue("uModel", model);

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));

    int numLines = 37;
    glDrawArrays(GL_LINES, 0, numLines * 2);
    glDrawArrays(GL_TRIANGLES, numLines * 2, 3);

    m_vbo.release();
    m_vao.release();
}

// ============================================================================
// Motor RPM Gauge Implementation
// ============================================================================

MotorRpmGauge::MotorRpmGauge(int motorIndex, QWidget* parent)
    : QOpenGLWidget(parent), m_motorIndex(motorIndex) {
    setMinimumSize(120, 120);
}

MotorRpmGauge::~MotorRpmGauge() {
    makeCurrent();
    delete m_program;
    doneCurrent();
}

void MotorRpmGauge::setRpm(float rpm) {
    m_rpm = std::clamp(rpm, 0.0f, m_maxRpm);
    update();
}

void MotorRpmGauge::setMaxRpm(float maxRpm) {
    m_maxRpm = maxRpm;
}

void MotorRpmGauge::setLabel(const QString& label) {
    m_label = label;
}

void MotorRpmGauge::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    createShaders();
    createGeometry();
}

void MotorRpmGauge::createShaders() {
    m_program = new QOpenGLShaderProgram(this);
    m_program->addShaderFromSourceCode(QOpenGLShader::Vertex,
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec4 aColor;\n"
        "uniform mat4 uProjection;\n"
        "uniform mat4 uModel;\n"
        "out vec4 vColor;\n"
        "void main() {\n"
        "    gl_Position = uProjection * uModel * vec4(aPos, 1.0);\n"
        "    vColor = aColor;\n"
        "}\n");
    m_program->addShaderFromSourceCode(QOpenGLShader::Fragment,
        "#version 330 core\n"
        "in vec4 vColor;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    FragColor = vColor;\n"
        "}\n");
    m_program->link();
}

void MotorRpmGauge::createGeometry() {
    m_vao.create();
    m_vao.bind();
    m_vbo.create();
    m_vbo.bind();
    m_vao.release();
    m_vbo.release();
}

void MotorRpmGauge::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
    m_projection.setToIdentity();
    const float aspect = float(w) / float(h);
    const float halfWidth = 1.2f * std::max(aspect, 1.0f);
    const float halfHeight = 1.2f * std::max(1.0f / aspect, 1.0f);
    m_projection.ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, -1.0f, 1.0f);
}

void MotorRpmGauge::paintGL() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_program->bind();
    m_program->setUniformValue("uProjection", m_projection);
    QMatrix4x4 model;
    model.setToIdentity();
    m_program->setUniformValue("uModel", model);

    // Background arc
    drawArc(-135.0f, 270.0f, QColor::fromRgbF(0.2f, 0.2f, 0.2f, 1.0f), 0.15f);

    // Colored arcs (green, yellow, red zones)
    float rpmRatio = m_rpm / m_maxRpm;
    float sweepAngle = -135.0f + 270.0f * rpmRatio;

    if (rpmRatio < 0.7f) {
        drawArc(-135.0f, sweepAngle + 135.0f, QColor::fromRgbF(0.0f, 0.8f, 0.0f, 1.0f), 0.15f);
    } else if (rpmRatio < 0.9f) {
        drawArc(-135.0f, 270.0f * 0.7f, QColor::fromRgbF(0.0f, 0.8f, 0.0f, 1.0f), 0.15f);
        drawArc(-135.0f + 270.0f * 0.7f, sweepAngle + 135.0f - 270.0f * 0.7f, QColor::fromRgbF(1.0f, 0.8f, 0.0f, 1.0f), 0.15f);
    } else {
        drawArc(-135.0f, 270.0f * 0.7f, QColor::fromRgbF(0.0f, 0.8f, 0.0f, 1.0f), 0.15f);
        drawArc(-135.0f + 270.0f * 0.7f, 270.0f * 0.2f, QColor::fromRgbF(1.0f, 0.8f, 0.0f, 1.0f), 0.15f);
        drawArc(-135.0f + 270.0f * 0.9f, sweepAngle + 135.0f - 270.0f * 0.9f, QColor::fromRgbF(1.0f, 0.0f, 0.0f, 1.0f), 0.15f);
    }

    // Needle
    float needleAngle = -135.0f + 270.0f * rpmRatio;
    drawNeedle(needleAngle, QColor::fromRgbF(1.0f, 1.0f, 1.0f, 1.0f));

    // Center hub
    QVector<float> hubVertices;
    const QColor hubColor = QColor::fromRgbF(0.3f, 0.3f, 0.3f, 1.0f);
    for (int i = 0; i <= 16; ++i) {
        float angle = 2.0f * M_PI * float(i) / 16.0f;
        hubVertices << 0.1f * cos(angle) << 0.1f * sin(angle) << 0.0f
                    << hubColor.redF() << hubColor.greenF() << hubColor.blueF() << hubColor.alphaF();
    }
    hubVertices << 0.0f << 0.0f << 0.0f << hubColor.redF() << hubColor.greenF() << hubColor.blueF() << hubColor.alphaF();

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(hubVertices.constData(), hubVertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_TRIANGLE_FAN, 0, 18);
    m_vbo.release();
    m_vao.release();

    m_program->release();
    drawText();
}

void MotorRpmGauge::drawArc(float startAngle, float spanAngle, const QColor& color, float thickness) {
    QVector<float> vertices;
    int segments = std::max(1, int(std::abs(spanAngle) / 2.0f));

    for (int i = 0; i <= segments; ++i) {
        float angle = (startAngle + spanAngle * float(i) / segments) * M_PI / 180.0f;
        float r1 = 0.7f - thickness/2;
        float r2 = 0.7f + thickness/2;
        vertices << r1 * std::sin(angle) << r1 * std::cos(angle) << 0.0f
                 << color.redF() << color.greenF() << color.blueF() << color.alphaF();
        vertices << r2 * std::sin(angle) << r2 * std::cos(angle) << 0.0f
                 << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    }

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, (segments + 1) * 2);
    m_vbo.release();
    m_vao.release();
}

void MotorRpmGauge::drawNeedle(float angle, const QColor& color) {
    float rad = angle * M_PI / 180.0f;
    QVector<float> vertices;
    vertices << 0.0f << 0.0f << 0.0f << color.redF() << color.greenF() << color.blueF() << color.alphaF();
    vertices << 0.65f * std::sin(rad) << 0.65f * std::cos(rad) << 0.0f
             << color.redF() << color.greenF() << color.blueF() << color.alphaF();

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_LINES, 0, 2);
    m_vbo.release();
    m_vao.release();
}

void MotorRpmGauge::drawText() {
    // Use QPainter for text rendering
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // Motor label
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Monospace", 14, QFont::Bold));
    painter.drawText(rect(), Qt::AlignBottom | Qt::AlignHCenter, m_label);

    // RPM value
    painter.setFont(QFont("Monospace", 18, QFont::Bold));
    painter.drawText(rect(), Qt::AlignCenter, QString("%1").arg(int(m_rpm)));

    painter.end();
}

// ============================================================================
// Battery Telemetry Implementation
// ============================================================================

BatteryTelemetry::BatteryTelemetry(QWidget* parent)
    : QOpenGLWidget(parent) {
    setMinimumSize(200, 100);
}

BatteryTelemetry::~BatteryTelemetry() {
    makeCurrent();
    delete m_program;
    doneCurrent();
}

void BatteryTelemetry::setState(double voltage, double current, double soc, double temperature) {
    m_voltage = voltage;
    m_current = current;
    m_soc = std::clamp(soc, 0.0, 1.0);
    m_temperature = temperature;
    update();
}

void BatteryTelemetry::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    createShaders();
    createGeometry();
}

void BatteryTelemetry::createShaders() {
    m_program = new QOpenGLShaderProgram(this);
    m_program->addShaderFromSourceCode(QOpenGLShader::Vertex,
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec4 aColor;\n"
        "uniform mat4 uProjection;\n"
        "uniform mat4 uModel;\n"
        "out vec4 vColor;\n"
        "void main() {\n"
        "    gl_Position = uProjection * uModel * vec4(aPos, 1.0);\n"
        "    vColor = aColor;\n"
        "}\n");
    m_program->addShaderFromSourceCode(QOpenGLShader::Fragment,
        "#version 330 core\n"
        "in vec4 vColor;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    FragColor = vColor;\n"
        "}\n");
    m_program->link();
}

void BatteryTelemetry::createGeometry() {
    m_vao.create();
    m_vao.bind();
    m_vbo.create();
    m_vbo.bind();
    m_vao.release();
    m_vbo.release();
}

void BatteryTelemetry::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
    m_projection.setToIdentity();
    m_projection.ortho(-2.0f, 2.0f, -1.0f, 1.0f, -1.0f, 1.0f);
}

void BatteryTelemetry::paintGL() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_program->bind();
    m_program->setUniformValue("uProjection", m_projection);

    drawBatteryIcon(m_soc);
    drawBars();

    m_program->release();
    drawText();
}

void BatteryTelemetry::drawBatteryIcon(double soc) {
    QVector<float> vertices;

    // Battery outline
    const QColor outlineColor = QColor::fromRgbF(1.0f, 1.0f, 1.0f, 1.0f);
    float w = 1.0f, h = 0.5f;
    float x = -w/2, y = -h/2;

    // Body
    vertices << x << y << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x+w << y << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x+w << y+h << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x << y+h << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x << y << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();

    // Terminal
    vertices << x+w << y+h*0.2f << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x+w+0.1f << y+h*0.2f << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x+w+0.1f << y+h*0.8f << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x+w << y+h*0.8f << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();
    vertices << x+w << y+h*0.2f << 0.0f << outlineColor.redF() << outlineColor.greenF() << outlineColor.blueF() << outlineColor.alphaF();

    // Fill level
    QColor fillColor = (soc > 0.3) ? QColor::fromRgbF(0.0f, 0.8f, 0.0f, 1.0f) : QColor::fromRgbF(1.0f, 0.0f, 0.0f, 1.0f);
    float fillW = (w - 0.04f) * soc;
    float fillX = x + 0.02f;
    float fillY = y + 0.02f;
    float fillH = h - 0.04f;

    vertices << fillX << fillY << 0.0f << fillColor.redF() << fillColor.greenF() << fillColor.blueF() << fillColor.alphaF();
    vertices << fillX+fillW << fillY << 0.0f << fillColor.redF() << fillColor.greenF() << fillColor.blueF() << fillColor.alphaF();
    vertices << fillX+fillW << fillY+fillH << 0.0f << fillColor.redF() << fillColor.greenF() << fillColor.blueF() << fillColor.alphaF();
    vertices << fillX << fillY+fillH << 0.0f << fillColor.redF() << fillColor.greenF() << fillColor.blueF() << fillColor.alphaF();
    vertices << fillX << fillY << 0.0f << fillColor.redF() << fillColor.greenF() << fillColor.blueF() << fillColor.alphaF();

    QMatrix4x4 model;
    model.setToIdentity();
    m_program->setUniformValue("uModel", model);

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_LINE_STRIP, 0, 5);
    glDrawArrays(GL_LINE_STRIP, 5, 5);
    glDrawArrays(GL_TRIANGLE_FAN, 10, 5);
    m_vbo.release();
    m_vao.release();
}

void BatteryTelemetry::drawBars() {
    // Current bar (left)
    QVector<float> vertices;
    float barW = 0.3f;
    float barH = m_current / 50.0f * 0.8f;  // Scale to 50A max
    barH = std::clamp(barH, 0.0f, 0.8f);

    QColor currColor = (m_current > 0) ? QColor::fromRgbF(1.0f, 0.5f, 0.0f, 1.0f) : QColor::fromRgbF(0.0f, 0.5f, 1.0f, 1.0f);
    float x = -1.5f;
    float y = -0.4f;

    vertices << x << y << 0.0f << currColor.redF() << currColor.greenF() << currColor.blueF() << currColor.alphaF();
    vertices << x+barW << y << 0.0f << currColor.redF() << currColor.greenF() << currColor.blueF() << currColor.alphaF();
    vertices << x+barW << y+barH << 0.0f << currColor.redF() << currColor.greenF() << currColor.blueF() << currColor.alphaF();
    vertices << x << y+barH << 0.0f << currColor.redF() << currColor.greenF() << currColor.blueF() << currColor.alphaF();
    vertices << x << y << 0.0f << currColor.redF() << currColor.greenF() << currColor.blueF() << currColor.alphaF();

    // Temperature bar (right)
    float tempH = (m_temperature - 20.0f) / 60.0f * 0.8f;  // 20-80°C
    tempH = std::clamp(tempH, 0.0f, 0.8f);

    QColor tempColor = (m_temperature > 50.0f) ? QColor::fromRgbF(1.0f, 0.0f, 0.0f, 1.0f) : QColor::fromRgbF(0.0f, 0.8f, 0.0f, 1.0f);
    x = 1.2f;

    vertices << x << y << 0.0f << tempColor.redF() << tempColor.greenF() << tempColor.blueF() << tempColor.alphaF();
    vertices << x+barW << y << 0.0f << tempColor.redF() << tempColor.greenF() << tempColor.blueF() << tempColor.alphaF();
    vertices << x+barW << y+tempH << 0.0f << tempColor.redF() << tempColor.greenF() << tempColor.blueF() << tempColor.alphaF();
    vertices << x << y+tempH << 0.0f << tempColor.redF() << tempColor.greenF() << tempColor.blueF() << tempColor.alphaF();
    vertices << x << y << 0.0f << tempColor.redF() << tempColor.greenF() << tempColor.blueF() << tempColor.alphaF();

    QMatrix4x4 model;
    model.setToIdentity();
    m_program->setUniformValue("uModel", model);

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_TRIANGLE_FAN, 0, 5);
    glDrawArrays(GL_TRIANGLE_FAN, 5, 5);
    m_vbo.release();
    m_vao.release();
}

void BatteryTelemetry::drawText() {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor(255, 255, 255));

    const int center = height() / 2;
    painter.setFont(QFont("Monospace", 12));
    painter.drawText(QRect(0, 0, width(), center * 3 / 4), Qt::AlignCenter,
                     QString("%1 V   %2%").arg(m_voltage, 0, 'f', 1).arg(int(m_soc * 100)));
    painter.drawText(QRect(0, center * 5 / 4, width(), height() - center * 5 / 4),
                     Qt::AlignCenter,
                     QString("%1 A   %2 °C").arg(m_current, 0, 'f', 1).arg(int(m_temperature)));

    painter.end();
}

// ============================================================================
// Drone 3D View Implementation
// ============================================================================

Drone3DView::Drone3DView(QWidget* parent)
    : QOpenGLWidget(parent) {
    QSurfaceFormat surface = format();
    surface.setDepthBufferSize(24);
    setFormat(surface);
    setMinimumSize(400, 300);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

Drone3DView::~Drone3DView() {
    makeCurrent();
    delete m_program;
    delete m_lineProgram;
    doneCurrent();
}

void Drone3DView::setState(const QVector3D& position, const QQuaternion& orientation,
                           const std::array<float, 4>& motorRpms) {
    m_position = position;
    m_orientation = orientation;
    m_motorRpms = motorRpms;
    updateCamera();
    update();
}

void Drone3DView::setCameraMode(int mode) {
    m_cameraMode = mode;
    updateCamera();
    update();
}

void Drone3DView::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

    createShaders();
    createDroneGeometry();
    createGroundGeometry();
    updateCamera();
}

void Drone3DView::createShaders() {
    m_program = new QOpenGLShaderProgram(this);
    m_program->addShaderFromSourceCode(QOpenGLShader::Vertex,
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec4 aColor;\n"
        "uniform mat4 uProjection;\n"
        "uniform mat4 uView;\n"
        "uniform mat4 uModel;\n"
        "out vec4 vColor;\n"
        "void main() {\n"
        "    gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);\n"
        "    vColor = aColor;\n"
        "}\n");
    m_program->addShaderFromSourceCode(QOpenGLShader::Fragment,
        "#version 330 core\n"
        "in vec4 vColor;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    FragColor = vColor;\n"
        "}\n");
    m_program->link();

    m_lineProgram = new QOpenGLShaderProgram(this);
    m_lineProgram->addShaderFromSourceCode(QOpenGLShader::Vertex,
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "uniform mat4 uProjection;\n"
        "uniform mat4 uView;\n"
        "uniform mat4 uModel;\n"
        "void main() {\n"
        "    gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);\n"
        "}\n");
    m_lineProgram->addShaderFromSourceCode(QOpenGLShader::Fragment,
        "#version 330 core\n"
        "uniform vec4 uColor;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    FragColor = uColor;\n"
        "}\n");
    m_lineProgram->link();
}

void Drone3DView::createDroneGeometry() {
    m_droneVao.create();
    m_droneVao.bind();
    m_droneVbo.create();
    m_droneVbo.bind();
    m_droneVao.release();
    m_droneVbo.release();
}

void Drone3DView::createGroundGeometry() {
    m_groundVao.create();
    m_groundVao.bind();
    m_groundVbo.create();
    m_groundVbo.bind();

    // Ground grid
    QVector<float> vertices;
    float size = 50.0f;
    int divisions = 20;

    for (int i = 0; i <= divisions; ++i) {
        float pos = -size/2 + size * float(i) / divisions;
        // Lines parallel to X
        vertices << pos << -size/2 << 0.0f;
        vertices << pos <<  size/2 << 0.0f;
        // Lines parallel to Y
        vertices << -size/2 << pos << 0.0f;
        vertices <<  size/2 << pos << 0.0f;
    }

    m_groundVbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_lineProgram->bind();
    m_lineProgram->enableAttributeArray(0);
    m_lineProgram->setAttributeBuffer(0, GL_FLOAT, 0, 3, 3 * sizeof(float));
    m_lineProgram->release();

    m_groundVao.release();
    m_groundVbo.release();
}

void Drone3DView::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
    m_projection.setToIdentity();
    m_projection.perspective(45.0f, float(w) / float(h), 0.1f, 100.0f);
}

void Drone3DView::paintGL() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    drawGround();
    drawDrone();
    drawAxes();
}

void Drone3DView::drawDrone() {
    m_program->bind();
    m_program->setUniformValue("uProjection", m_projection);
    m_program->setUniformValue("uView", m_view);

    // Build drone model matrix
    QMatrix4x4 model;
    model.translate(m_position);
    model.rotate(m_orientation);

    m_program->setUniformValue("uModel", model);

    // Drone geometry - frame arms (X configuration)
    float armLen = 0.12f;  // 12cm arms
    float armW = 0.015f;
    float bodySize = 0.04f;

    QVector<float> vertices;

    // Center body (cube)
    const QColor bodyColor = QColor::fromRgbF(0.3f, 0.3f, 0.5f, 1.0f);
    float hs = bodySize / 2;
    // 8 corners of cube
    float bodyVerts[8][3] = {
        {-hs, -hs, -hs}, {hs, -hs, -hs}, {hs, hs, -hs}, {-hs, hs, -hs},
        {-hs, -hs, hs},  {hs, -hs, hs},  {hs, hs, hs},  {-hs, hs, hs}
    };
    int bodyIndices[36] = {
        0,1,2, 2,3,0,  // bottom
        4,5,6, 6,7,4,  // top
        0,1,5, 5,4,0,  // front
        2,3,7, 7,6,2,  // back
        0,3,7, 7,4,0,  // left
        1,2,6, 6,5,1   // right
    };
    for (int idx : bodyIndices) {
        vertices << bodyVerts[idx][0] << bodyVerts[idx][1] << bodyVerts[idx][2]
                 << bodyColor.redF() << bodyColor.greenF() << bodyColor.blueF() << bodyColor.alphaF();
    }

    // Arms (4 arms at 45 degrees)
    const QColor armColor = QColor::fromRgbF(0.2f, 0.2f, 0.3f, 1.0f);
    for (int i = 0; i < 4; ++i) {
        float angle = (i * 90.0f + 45.0f) * M_PI / 180.0f;
        for (int idx : bodyIndices) {
            const float along = bodyVerts[idx][0] / hs * armLen / 2 + armLen / 2;
            const float across = bodyVerts[idx][1] / hs * armW / 2;
            vertices << along * cos(angle) - across * sin(angle)
                     << along * sin(angle) + across * cos(angle)
                     << bodyVerts[idx][2] * 0.5f
                     << armColor.redF() << armColor.greenF() << armColor.blueF() << armColor.alphaF();
        }
    }

    // Motors (at arm ends)
    for (int i = 0; i < 4; ++i) {
        float angle = (i * 90.0f + 45.0f) * M_PI / 180.0f;
        float mx = armLen * cos(angle);
        float my = armLen * sin(angle);

        // Motor RPM affects color intensity
        float rpmNorm = std::min(m_motorRpms[i] / 20000.0f, 1.0f);
        const QColor motorColor = QColor::fromRgbF(0.8f * rpmNorm, 0.2f + 0.6f * rpmNorm, 0.1f, 1.0f);

        // Motor as small cylinder (approximated as box)
        float ms = 0.02f;
        float mhs = ms / 2;
        float mVerts[8][3] = {
            {mx-mhs, my-mhs, -mhs}, {mx+mhs, my-mhs, -mhs}, {mx+mhs, my+mhs, -mhs}, {mx-mhs, my+mhs, -mhs},
            {mx-mhs, my-mhs, mhs},  {mx+mhs, my-mhs, mhs},  {mx+mhs, my+mhs, mhs},  {mx-mhs, my+mhs, mhs}
        };
        for (int idx : bodyIndices) {
            vertices << mVerts[idx][0] << mVerts[idx][1] << mVerts[idx][2]
                     << motorColor.redF() << motorColor.greenF() << motorColor.blueF() << motorColor.alphaF();
        }
    }

    m_droneVao.bind();
    m_droneVbo.bind();
    m_droneVbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_TRIANGLES, 0, vertices.size() / 7);
    m_droneVbo.release();
    m_droneVao.release();

    m_program->release();
}

void Drone3DView::drawGround() {
    m_lineProgram->bind();
    m_lineProgram->setUniformValue("uProjection", m_projection);
    m_lineProgram->setUniformValue("uView", m_view);
    m_lineProgram->setUniformValue("uColor", QVector4D(0.2f, 0.2f, 0.3f, 1.0f));

    QMatrix4x4 model;
    model.setToIdentity();
    m_lineProgram->setUniformValue("uModel", model);

    m_groundVao.bind();
    glDrawArrays(GL_LINES, 0, 84);  // 21 lines * 2 * 2 vertices
    m_groundVao.release();

    m_lineProgram->release();
}

void Drone3DView::drawAxes() {
    m_lineProgram->bind();
    m_lineProgram->setUniformValue("uProjection", m_projection);
    m_lineProgram->setUniformValue("uView", m_view);

    QMatrix4x4 model;
    model.translate(m_position);
    model.rotate(m_orientation);
    m_lineProgram->setUniformValue("uModel", model);

    m_droneVao.bind();

    // X axis (red)
    m_lineProgram->setUniformValue("uColor", QVector4D(1.0f, 0.0f, 0.0f, 1.0f));
    float xAxis[6] = {0,0,0, 0.5f,0,0};
    QOpenGLBuffer axisVbo;
    axisVbo.create();
    axisVbo.bind();
    axisVbo.allocate(xAxis, sizeof(xAxis));
    m_lineProgram->enableAttributeArray(0);
    m_lineProgram->setAttributeBuffer(0, GL_FLOAT, 0, 3, 3 * sizeof(float));
    glDrawArrays(GL_LINES, 0, 2);
    axisVbo.release();

    // Y axis (green)
    m_lineProgram->setUniformValue("uColor", QVector4D(0.0f, 1.0f, 0.0f, 1.0f));
    float yAxis[6] = {0,0,0, 0,0.5f,0};
    axisVbo.create();
    axisVbo.bind();
    axisVbo.allocate(yAxis, sizeof(yAxis));
    m_lineProgram->enableAttributeArray(0);
    m_lineProgram->setAttributeBuffer(0, GL_FLOAT, 0, 3, 3 * sizeof(float));
    glDrawArrays(GL_LINES, 0, 2);
    axisVbo.release();

    // Z axis (blue)
    m_lineProgram->setUniformValue("uColor", QVector4D(0.0f, 0.0f, 1.0f, 1.0f));
    float zAxis[6] = {0,0,0, 0,0,0.5f};
    axisVbo.create();
    axisVbo.bind();
    axisVbo.allocate(zAxis, sizeof(zAxis));
    m_lineProgram->enableAttributeArray(0);
    m_lineProgram->setAttributeBuffer(0, GL_FLOAT, 0, 3, 3 * sizeof(float));
    glDrawArrays(GL_LINES, 0, 2);
    axisVbo.release();
    m_droneVao.release();

    m_lineProgram->release();
}

void Drone3DView::updateCamera() {
    m_view.setToIdentity();

    switch (m_cameraMode) {
        case 0: { // Follow mode
            QVector3D offset(0, -m_cameraDistance, m_cameraDistance * 0.5f);
            m_cameraPos = m_position + offset;
            m_cameraTarget = m_position;
            break;
        }
        case 1: { // Top-down
            m_cameraPos = m_position + QVector3D(0, 0, m_cameraDistance);
            m_cameraTarget = m_position;
            break;
        }
        case 2: { // Free camera
            float radAz = m_cameraAzimuth * M_PI / 180.0f;
            float radEl = m_cameraElevation * M_PI / 180.0f;
            float x = m_cameraDistance * cos(radEl) * sin(radAz);
            float y = m_cameraDistance * cos(radEl) * cos(radAz);
            float z = m_cameraDistance * sin(radEl);
            m_cameraPos = m_position + QVector3D(x, y, z);
            m_cameraTarget = m_position;
            break;
        }
    }

    const QVector3D up = m_cameraMode == 1 ? QVector3D(0, 1, 0) : QVector3D(0, 0, 1);
    m_view.lookAt(m_cameraPos, m_cameraTarget, up);
}

void Drone3DView::mousePressEvent(QMouseEvent* event) {
    m_lastMousePos = event->pos();
    setFocus();
}

void Drone3DView::mouseMoveEvent(QMouseEvent* event) {
    if (m_cameraMode == 2 && (event->buttons() & Qt::LeftButton)) {
        QPoint delta = event->pos() - m_lastMousePos;
        m_cameraAzimuth += delta.x() * 0.5f;
        m_cameraElevation = std::clamp(m_cameraElevation - delta.y() * 0.5f, -89.0f, 89.0f);
        m_lastMousePos = event->pos();
        updateCamera();
        update();
    }
}

void Drone3DView::wheelEvent(QWheelEvent* event) {
    if (m_cameraMode == 2) {
        m_cameraDistance = std::clamp(m_cameraDistance - event->angleDelta().y() * 0.01f, 1.0f, 50.0f);
        updateCamera();
        update();
    }
}

// ============================================================================
// Telemetry Plot Implementation
// ============================================================================

TelemetryPlot::TelemetryPlot(QWidget* parent)
    : QOpenGLWidget(parent) {
    setMinimumSize(400, 200);

    // Default series colors
    m_seriesColors["Position X"] = QColor::fromRgbF(1.0f, 0.0f, 0.0f, 1.0f);
    m_seriesColors["Position Y"] = QColor::fromRgbF(0.0f, 1.0f, 0.0f, 1.0f);
    m_seriesColors["Position Z"] = QColor::fromRgbF(0.0f, 0.0f, 1.0f, 1.0f);
    m_seriesColors["Velocity X"] = QColor::fromRgbF(1.0f, 0.5f, 0.0f, 1.0f);
    m_seriesColors["Velocity Y"] = QColor::fromRgbF(0.5f, 0.0f, 1.0f, 1.0f);
    m_seriesColors["Velocity Z"] = QColor::fromRgbF(0.0f, 1.0f, 1.0f, 1.0f);
    m_seriesColors["Roll"] = QColor::fromRgbF(1.0f, 0.0f, 0.0f, 1.0f);
    m_seriesColors["Pitch"] = QColor::fromRgbF(0.0f, 1.0f, 0.0f, 1.0f);
    m_seriesColors["Yaw"] = QColor::fromRgbF(0.0f, 0.0f, 1.0f, 1.0f);
    m_seriesColors["Battery"] = QColor::fromRgbF(1.0f, 1.0f, 0.0f, 1.0f);
}

TelemetryPlot::~TelemetryPlot() {
    makeCurrent();
    delete m_program;
    doneCurrent();
}

void TelemetryPlot::addDataPoint(const QString& series, double value) {
    double time = m_maxTime;
    m_series[series].append({time, value});

    // Keep only data within time window
    while (!m_series[series].isEmpty() &&
           m_series[series].first().time < m_maxTime - m_timeWindow) {
        m_series[series].removeFirst();
    }
}

void TelemetryPlot::setTimeWindow(double seconds) {
    m_timeWindow = seconds;
}

void TelemetryPlot::setSeriesLabels(const QStringList& labels) {
    m_labels = labels;
}

void TelemetryPlot::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    createShaders();
    createGeometry();
}

void TelemetryPlot::createShaders() {
    m_program = new QOpenGLShaderProgram(this);
    m_program->addShaderFromSourceCode(QOpenGLShader::Vertex,
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec4 aColor;\n"
        "uniform mat4 uProjection;\n"
        "uniform mat4 uModel;\n"
        "out vec4 vColor;\n"
        "void main() {\n"
        "    gl_Position = uProjection * uModel * vec4(aPos, 1.0);\n"
        "    vColor = aColor;\n"
        "}\n");
    m_program->addShaderFromSourceCode(QOpenGLShader::Fragment,
        "#version 330 core\n"
        "in vec4 vColor;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    FragColor = vColor;\n"
        "}\n");
    m_program->link();
}

void TelemetryPlot::createGeometry() {
    m_vao.create();
    m_vao.bind();
    m_vbo.create();
    m_vbo.bind();
    m_vao.release();
    m_vbo.release();
}

void TelemetryPlot::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
    m_projection.setToIdentity();
    m_projection.ortho(-m_timeWindow, 0, -1.2, 1.2, -1.0, 1.0);
}

void TelemetryPlot::paintGL() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_program->bind();
    m_program->setUniformValue("uProjection", m_projection);

    drawGrid();
    drawSeries();

    m_program->release();
    drawLegend();
}

void TelemetryPlot::drawGrid() {
    QVector<float> vertices;
    const QColor gridColor = QColor::fromRgbF(0.2f, 0.2f, 0.3f, 1.0f);

    // Vertical grid lines (time)
    for (int i = 0; i <= 10; ++i) {
        float x = -m_timeWindow * float(i) / 10.0f;
        vertices << x << -1.0f << 0.0f << gridColor.redF() << gridColor.greenF() << gridColor.blueF() << gridColor.alphaF();
        vertices << x << 1.0f << 0.0f << gridColor.redF() << gridColor.greenF() << gridColor.blueF() << gridColor.alphaF();
    }

    // Horizontal grid lines (value)
    for (int i = -10; i <= 10; ++i) {
        float y = float(i) / 10.0f;
        vertices << -m_timeWindow << y << 0.0f << gridColor.redF() << gridColor.greenF() << gridColor.blueF() << gridColor.alphaF();
        vertices << 0.0f << y << 0.0f << gridColor.redF() << gridColor.greenF() << gridColor.blueF() << gridColor.alphaF();
    }

    // Axes
    const QColor axisColor = QColor::fromRgbF(0.5f, 0.5f, 0.5f, 1.0f);
    vertices << -m_timeWindow << 0.0f << 0.0f << axisColor.redF() << axisColor.greenF() << axisColor.blueF() << axisColor.alphaF();
    vertices << 0.0f << 0.0f << 0.0f << axisColor.redF() << axisColor.greenF() << axisColor.blueF() << axisColor.alphaF();
    vertices << 0.0f << -1.0f << 0.0f << axisColor.redF() << axisColor.greenF() << axisColor.blueF() << axisColor.alphaF();
    vertices << 0.0f << 1.0f << 0.0f << axisColor.redF() << axisColor.greenF() << axisColor.blueF() << axisColor.alphaF();

    QMatrix4x4 model;
    model.setToIdentity();
    m_program->setUniformValue("uModel", model);

    m_vao.bind();
    m_vbo.bind();
    m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
    m_program->enableAttributeArray(0);
    m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
    m_program->enableAttributeArray(1);
    m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
    glDrawArrays(GL_LINES, 0, vertices.size() / 7);
    m_vbo.release();
    m_vao.release();
}

void TelemetryPlot::drawSeries() {
    for (auto it = m_series.constBegin(); it != m_series.constEnd(); ++it) {
        const QString& name = it.key();
        const QVector<DataPoint>& points = it.value();
        if (points.size() < 2) continue;

        QColor color = m_seriesColors.value(name, QColor::fromRgbF(1.0f, 1.0f, 1.0f, 1.0f));

        QVector<float> vertices;
        for (const DataPoint& p : points) {
            // Normalize time to [-timeWindow, 0]
            float x = float(p.time - m_maxTime);
            // Value stays as-is (assumed to be in -1..1 range)
            float y = float(std::clamp(p.value, -1.0, 1.0));
            vertices << x << y << 0.0f
                     << color.redF() << color.greenF() << color.blueF() << color.alphaF();
        }

        QMatrix4x4 model;
        model.setToIdentity();
        m_program->setUniformValue("uModel", model);

        m_vao.bind();
        m_vbo.bind();
        m_vbo.allocate(vertices.constData(), vertices.size() * sizeof(float));
        m_program->enableAttributeArray(0);
        m_program->setAttributeBuffer(0, GL_FLOAT, 0, 3, 7 * sizeof(float));
        m_program->enableAttributeArray(1);
        m_program->setAttributeBuffer(1, GL_FLOAT, 3 * sizeof(float), 4, 7 * sizeof(float));
        glDrawArrays(GL_LINE_STRIP, 0, points.size());
        m_vbo.release();
        m_vao.release();
    }
}

void TelemetryPlot::drawLegend() {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Monospace", 10));

    int y = 20;
    for (const QString& label : m_labels) {
        if (m_series.contains(label)) {
            QColor color = m_seriesColors.value(label, Qt::white);
            painter.fillRect(10, y - 8, 20, 12, color);
            painter.drawText(35, y, label);
            y += 18;
        }
    }
    painter.end();
}

// ============================================================================
// PID Tuning Panel Implementation
// ============================================================================

PidTuningPanel::PidTuningPanel(MavlinkInterface* mavlink, FirmwareInterface* firmware, QWidget* parent)
    : QWidget(parent), m_mavlink(mavlink), m_firmware(firmware) {
    setupUi();

    // Initialize parameter info with ranges
    m_paramInfo["MC_ROLL_P"] = {"MC_ROLL_P", 0.0f, 20.0f, 0.1f};
    m_paramInfo["MC_ROLL_I"] = {"MC_ROLL_I", 0.0f, 5.0f, 0.01f};
    m_paramInfo["MC_ROLL_D"] = {"MC_ROLL_D", 0.0f, 1.0f, 0.001f};

    m_paramInfo["MC_PITCH_P"] = {"MC_PITCH_P", 0.0f, 20.0f, 0.1f};
    m_paramInfo["MC_PITCH_I"] = {"MC_PITCH_I", 0.0f, 5.0f, 0.01f};
    m_paramInfo["MC_PITCH_D"] = {"MC_PITCH_D", 0.0f, 1.0f, 0.001f};

    m_paramInfo["MC_YAW_P"] = {"MC_YAW_P", 0.0f, 20.0f, 0.1f};
    m_paramInfo["MC_YAW_I"] = {"MC_YAW_I", 0.0f, 5.0f, 0.01f};
    m_paramInfo["MC_YAW_D"] = {"MC_YAW_D", 0.0f, 1.0f, 0.001f};

    m_paramInfo["MC_ROLLRATE_P"] = {"MC_ROLLRATE_P", 0.0f, 1.0f, 0.01f};
    m_paramInfo["MC_ROLLRATE_I"] = {"MC_ROLLRATE_I", 0.0f, 1.0f, 0.01f};
    m_paramInfo["MC_ROLLRATE_D"] = {"MC_ROLLRATE_D", 0.0f, 0.1f, 0.0001f};

    m_paramInfo["MC_PITCHRATE_P"] = {"MC_PITCHRATE_P", 0.0f, 1.0f, 0.01f};
    m_paramInfo["MC_PITCHRATE_I"] = {"MC_PITCHRATE_I", 0.0f, 1.0f, 0.01f};
    m_paramInfo["MC_PITCHRATE_D"] = {"MC_PITCHRATE_D", 0.0f, 0.1f, 0.0001f};

    m_paramInfo["MC_YAWRATE_P"] = {"MC_YAWRATE_P", 0.0f, 1.0f, 0.01f};
    m_paramInfo["MC_YAWRATE_I"] = {"MC_YAWRATE_I", 0.0f, 1.0f, 0.01f};
    m_paramInfo["MC_YAWRATE_D"] = {"MC_YAWRATE_D", 0.0f, 0.1f, 0.0001f};

    m_paramInfo["MPC_THR_HOVER"] = {"MPC_THR_HOVER", 0.0f, 1.0f, 0.01f};
    m_paramInfo["MPC_THR_MIN"] = {"MPC_THR_MIN", 0.0f, 0.5f, 0.01f};
    m_paramInfo["MPC_THR_MAX"] = {"MPC_THR_MAX", 0.5f, 1.0f, 0.01f};

    m_paramInfo["BAT_N_CELLS"] = {"BAT_N_CELLS", 1.0f, 6.0f, 1.0f};
    m_paramInfo["BAT_CAPACITY"] = {"BAT_CAPACITY", 100.0f, 10000.0f, 10.0f};

    refreshFromMavlink();
}

PidTuningPanel::~PidTuningPanel() = default;

void PidTuningPanel::setupUi() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(8, 8, 8, 8);

    // Title
    QLabel* title = new QLabel("PID Tuning & Parameters", this);
    title->setStyleSheet("font-size: 16px; font-weight: bold; color: #ffffff;");
    title->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(title);

    // Scroll area for parameters
    QScrollArea* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QWidget* scrollContent = new QWidget();
    QVBoxLayout* scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setSpacing(8);

    // Attitude PIDs (outer loop)
    addPidGroup("Attitude P (Outer Loop)", {"MC_ROLL_P", "MC_PITCH_P", "MC_YAW_P"}, scrollLayout);
    addPidGroup("Attitude I (Outer Loop)", {"MC_ROLL_I", "MC_PITCH_I", "MC_YAW_I"}, scrollLayout);
    addPidGroup("Attitude D (Outer Loop)", {"MC_ROLL_D", "MC_PITCH_D", "MC_YAW_D"}, scrollLayout);

    // Rate PIDs (inner loop)
    addPidGroup("Rate P (Inner Loop)", {"MC_ROLLRATE_P", "MC_PITCHRATE_P", "MC_YAWRATE_P"}, scrollLayout);
    addPidGroup("Rate I (Inner Loop)", {"MC_ROLLRATE_I", "MC_PITCHRATE_I", "MC_YAWRATE_I"}, scrollLayout);
    addPidGroup("Rate D (Inner Loop)", {"MC_ROLLRATE_D", "MC_PITCHRATE_D", "MC_YAWRATE_D"}, scrollLayout);

    // Throttle / Battery
    addPidGroup("Throttle & Battery", {"MPC_THR_HOVER", "MPC_THR_MIN", "MPC_THR_MAX",
                                        "BAT_N_CELLS", "BAT_CAPACITY"}, scrollLayout);

    scrollLayout->addStretch();
    scrollArea->setWidget(scrollContent);
    mainLayout->addWidget(scrollArea);

    // Buttons
    QHBoxLayout* btnLayout = new QHBoxLayout();
    m_fetchBtn = new QPushButton("Fetch All from FC", this);
    m_writeBtn = new QPushButton("Write All to FC", this);
    m_fetchBtn->setStyleSheet("padding: 8px; font-weight: bold;");
    m_writeBtn->setStyleSheet("padding: 8px; font-weight: bold; background-color: #2a7;");

    connect(m_fetchBtn, &QPushButton::clicked, this, &PidTuningPanel::onFetchAllParams);
    connect(m_writeBtn, &QPushButton::clicked, this, &PidTuningPanel::onWriteAllParams);

    btnLayout->addWidget(m_fetchBtn);
    btnLayout->addWidget(m_writeBtn);
    mainLayout->addLayout(btnLayout);
}

void PidTuningPanel::addPidGroup(const QString& title, const QStringList& paramNames, QVBoxLayout* parentLayout) {
    QGroupBox* group = new QGroupBox(title, this);
    QVBoxLayout* groupLayout = new QVBoxLayout(group);

    for (const QString& paramName : paramNames) {
        auto it = m_paramInfo.find(paramName);
        if (it == m_paramInfo.end()) continue;

        const ParamInfo& info = it.value();

        QHBoxLayout* rowLayout = new QHBoxLayout();

        QLabel* label = new QLabel(paramName, this);
        label->setMinimumWidth(180);
        label->setStyleSheet("color: #cccccc; font-family: Monospace;");

        QDoubleSpinBox* spinBox = createSpinBox(paramName, info.min, info.max, info.step);
        m_spinBoxes[paramName] = spinBox;

        rowLayout->addWidget(label);
        rowLayout->addWidget(spinBox);
        rowLayout->addStretch();

        groupLayout->addLayout(rowLayout);
    }

    parentLayout->addWidget(group);
}

QDoubleSpinBox* PidTuningPanel::createSpinBox(const QString& paramName, float min, float max, float step) {
    QDoubleSpinBox* spinBox = new QDoubleSpinBox(this);
    spinBox->setRange(min, max);
    spinBox->setSingleStep(step);
    spinBox->setDecimals(step < 0.01f ? 4 : (step < 0.1f ? 3 : 2));
    spinBox->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
    spinBox->setMinimumWidth(100);
    spinBox->setStyleSheet(
        "QDoubleSpinBox {"
        "    background-color: #2a2a2a;"
        "    border: 1px solid #444;"
        "    color: #ffffff;"
        "    padding: 4px;"
        "}"
        "QDoubleSpinBox:focus {"
        "    border: 1px solid #0af;"
        "}"
    );

    connect(spinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &PidTuningPanel::onSpinBoxChanged);

    return spinBox;
}

void PidTuningPanel::refreshFromMavlink() {
    if (!m_mavlink) return;

    for (auto it = m_spinBoxes.begin(); it != m_spinBoxes.end(); ++it) {
        const QString& name = it.key();
        QDoubleSpinBox* spinBox = it.value();

        float value = m_mavlink->getParameter(name);
        spinBox->blockSignals(true);
        spinBox->setValue(value);
        spinBox->blockSignals(false);
    }
}

void PidTuningPanel::onSpinBoxChanged() {
    QDoubleSpinBox* spinBox = qobject_cast<QDoubleSpinBox*>(sender());
    if (!spinBox || !m_mavlink) return;

    // Find parameter name
    QString paramName;
    for (auto it = m_spinBoxes.begin(); it != m_spinBoxes.end(); ++it) {
        if (it.value() == spinBox) {
            paramName = it.key();
            break;
        }
    }

    if (!paramName.isEmpty()) {
        float value = static_cast<float>(spinBox->value());
        m_mavlink->setParameter(paramName, value);
        emit parameterChanged(paramName, value);
    }
}

void PidTuningPanel::onFetchAllParams() {
    if (m_mavlink) {
        m_mavlink->requestParameterList();
        // Refresh after a short delay
        QTimer::singleShot(500, this, &PidTuningPanel::refreshFromMavlink);
    }
}

void PidTuningPanel::onWriteAllParams() {
    if (!m_mavlink) return;

    for (auto it = m_spinBoxes.begin(); it != m_spinBoxes.end(); ++it) {
        const QString& name = it.key();
        float value = static_cast<float>(it.value()->value());
        m_mavlink->setParameter(name, value);
    }

    // Also trigger firmware to update its PID controllers
    if (m_firmware) {
        m_firmware->updatePidFromParameters();
    }
}

// ============================================================================
// Visualization Window Implementation
// ============================================================================

VisualizationWindow::VisualizationWindow(physics::PhysicsEngine* physicsEngine,
                                         MavlinkInterface* mavlinkInterface,
                                         FirmwareInterface* firmwareInterface,
                                         QWidget* parent)
    : QWidget(parent),
      m_physicsEngine(physicsEngine),
      m_mavlinkInterface(mavlinkInterface),
      m_firmwareInterface(firmwareInterface) {
    setWindowTitle("PicoLab Drone Simulator - Visualization");
    resize(1400, 900);

    setupLayout();
    setupPidTuningPanel();

    m_updateTimer = new QTimer(this);
    connect(m_updateTimer, &QTimer::timeout, this, &VisualizationWindow::onPhysicsUpdate);
}

VisualizationWindow::~VisualizationWindow() {
    stop();
}

void VisualizationWindow::setupLayout() {
    m_mainLayout = new QGridLayout(this);
    m_mainLayout->setSpacing(4);
    m_mainLayout->setContentsMargins(4, 4, 4, 4);

    // Row 0: Attitude indicator + Motor gauges + Battery
    m_attitudeIndicator = new AttitudeIndicator(this);
    m_mainLayout->addWidget(m_attitudeIndicator, 0, 0, 2, 1);

    for (int i = 0; i < 4; ++i) {
        m_motorGauges[i] = new MotorRpmGauge(i, this);
        m_motorGauges[i]->setLabel(QString("M%1").arg(i+1));
        m_motorGauges[i]->setMaxRpm(30000);
        m_mainLayout->addWidget(m_motorGauges[i], 0, 1 + i, 2, 1);
    }

    m_batteryTelemetry = new BatteryTelemetry(this);
    m_mainLayout->addWidget(m_batteryTelemetry, 0, 5, 2, 1);

    // Row 2-3: 3D view
    m_drone3DView = new Drone3DView(this);
    m_mainLayout->addWidget(m_drone3DView, 2, 0, 2, 6);

    // Row 4: Telemetry plot
    m_telemetryPlot = new TelemetryPlot(this);
    m_telemetryPlot->setSeriesLabels({"Position X", "Position Y", "Position Z",
                                       "Velocity X", "Velocity Y", "Velocity Z",
                                       "Roll", "Pitch", "Yaw", "Battery"});
    m_mainLayout->addWidget(m_telemetryPlot, 4, 0, 1, 6);

    // Stretch factors
    m_mainLayout->setRowStretch(0, 1);
    m_mainLayout->setRowStretch(1, 1);
    m_mainLayout->setRowStretch(2, 2);
    m_mainLayout->setRowStretch(3, 2);
    m_mainLayout->setRowStretch(4, 1);
    for (int i = 0; i < 6; ++i) {
        m_mainLayout->setColumnStretch(i, 1);
    }
}

void VisualizationWindow::setupPidTuningPanel() {
    if (m_mavlinkInterface) {
        m_pidTuningPanel = new PidTuningPanel(m_mavlinkInterface, m_firmwareInterface, this);
        m_mainLayout->addWidget(m_pidTuningPanel, 0, 6, 5, 1);
        m_mainLayout->setColumnStretch(6, 0);  // Fixed width for PID panel
        m_mainLayout->setColumnMinimumWidth(6, 350);
    }
}

void VisualizationWindow::start(int updateRateHz) {
    if (m_updateTimer->isActive()) return;
    int interval = 1000 / updateRateHz;
    m_updateTimer->start(interval);
}

void VisualizationWindow::stop() {
    m_updateTimer->stop();
}

void VisualizationWindow::onPhysicsUpdate() {
    if (!m_physicsEngine) return;

    // Get physics state
    auto state = m_physicsEngine->state();
    (void)m_physicsEngine->getImuReading();  // Available for future IMU visualization
    auto battery = m_physicsEngine->getBatteryState();
    auto motorRpms = m_physicsEngine->getMotorRpms();

    // Convert motor RPMs to float array
    std::array<float, 4> rpmArray;
    for (int i = 0; i < 4; ++i) {
        rpmArray[i] = float(motorRpms[i]);
    }

    // Update widgets
    m_attitudeIndicator->setOrientation(state.orientation);

    for (int i = 0; i < 4; ++i) {
        m_motorGauges[i]->setRpm(rpmArray[i]);
    }

    m_batteryTelemetry->setState(battery.voltage, battery.current, battery.soc, battery.temperature);
    m_drone3DView->setState(state.position, state.orientation, rpmArray);

    // Add telemetry data points (normalize for plotting)
    double simTime = state.time;
    m_maxTime = simTime;  // Update max time for plot window

    m_telemetryPlot->addDataPoint("Position X", state.position.x() / 10.0);
    m_telemetryPlot->addDataPoint("Position Y", state.position.y() / 10.0);
    m_telemetryPlot->addDataPoint("Position Z", state.position.z() / 10.0);
    m_telemetryPlot->addDataPoint("Velocity X", state.velocity.x() / 5.0);
    m_telemetryPlot->addDataPoint("Velocity Y", state.velocity.y() / 5.0);
    m_telemetryPlot->addDataPoint("Velocity Z", state.velocity.z() / 5.0);

    // Extract Euler angles for attitude plot
    QVector3D euler = state.orientation.toEulerAngles();
    m_telemetryPlot->addDataPoint("Roll", euler.x() / M_PI);
    m_telemetryPlot->addDataPoint("Pitch", euler.y() / M_PI);
    m_telemetryPlot->addDataPoint("Yaw", euler.z() / M_PI);
    m_telemetryPlot->addDataPoint("Battery", battery.soc * 2.0 - 1.0);  // Map 0..1 to -1..1
}

} // namespace simulation
} // namespace picolab