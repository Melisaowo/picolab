#pragma once

#include <QObject>
#include <QWidget>
#include <QGridLayout>
#include <QVector3D>
#include <QQuaternion>
#include <QTimer>
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QtOpenGLWidgets/QOpenGLWidget>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QMatrix4x4>
#include <QColor>
#include <QVector>
#include <QMap>
#include <QSlider>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <array>

namespace picolab {
namespace physics {
class PhysicsEngine;
}
namespace simulation {
class MavlinkInterface;
class FirmwareInterface;

// ============================================================================
// Attitude Indicator Widget (Artificial Horizon)
// ============================================================================
class AttitudeIndicator : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    explicit AttitudeIndicator(QWidget* parent = nullptr);
    ~AttitudeIndicator() override;

    void setOrientation(const QQuaternion& orientation);
    void setRollPitch(float roll, float pitch);

    // Test accessors
    QQuaternion orientation() const { return m_orientation; }
    float roll() const { return m_roll; }
    float pitch() const { return m_pitch; }

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    void createShaders();
    void createGeometry();
    void drawHorizon();
    void drawAircraftSymbol();
    void drawRollScale();

    QOpenGLShaderProgram* m_program = nullptr;
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vbo;
    QMatrix4x4 m_projection;

    QQuaternion m_orientation{1, 0, 0, 0};
    float m_roll = 0.0f;
    float m_pitch = 0.0f;

    struct Vertex {
        float x, y, z;
        float r, g, b, a;
    };
};

// ============================================================================
// Motor RPM Gauge Widget
// ============================================================================
class MotorRpmGauge : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    explicit MotorRpmGauge(int motorIndex, QWidget* parent = nullptr);
    ~MotorRpmGauge() override;

    void setRpm(float rpm);
    void setMaxRpm(float maxRpm);
    void setLabel(const QString& label);

    // Test accessors
    float rpm() const { return m_rpm; }
    float maxRpm() const { return m_maxRpm; }
    QString label() const { return m_label; }

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    void createShaders();
    void createGeometry();
    void drawArc(float startAngle, float spanAngle, const QColor& color, float thickness);
    void drawNeedle(float angle, const QColor& color);
    void drawText();

    QOpenGLShaderProgram* m_program = nullptr;
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vbo;
    QMatrix4x4 m_projection;

    int m_motorIndex = 0;
    float m_rpm = 0.0f;
    float m_maxRpm = 30000.0f;
    QString m_label = "M1";
};

// ============================================================================
// Battery Telemetry Widget
// ============================================================================
class BatteryTelemetry : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    explicit BatteryTelemetry(QWidget* parent = nullptr);
    ~BatteryTelemetry() override;

    void setState(double voltage, double current, double soc, double temperature);

    // Test accessors
    double voltage() const { return m_voltage; }
    double current() const { return m_current; }
    double soc() const { return m_soc; }
    double temperature() const { return m_temperature; }

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    void createShaders();
    void createGeometry();
    void drawBatteryIcon(double soc);
    void drawBars();
    void drawText();

    QOpenGLShaderProgram* m_program = nullptr;
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vbo;
    QMatrix4x4 m_projection;

    double m_voltage = 0.0;
    double m_current = 0.0;
    double m_soc = 1.0;
    double m_temperature = 25.0;
};

// ============================================================================
// 3D Drone View Widget
// ============================================================================
class Drone3DView : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    explicit Drone3DView(QWidget* parent = nullptr);
    ~Drone3DView() override;

    void setState(const QVector3D& position, const QQuaternion& orientation,
                  const std::array<float, 4>& motorRpms);
    void setCameraMode(int mode);  // 0=follow, 1=top-down, 2=free

    // Test accessors
    QVector3D position() const { return m_position; }
    QQuaternion orientation() const { return m_orientation; }
    std::array<float, 4> motorRpms() const { return m_motorRpms; }
    int cameraMode() const { return m_cameraMode; }

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void createShaders();
    void createDroneGeometry();
    void createGroundGeometry();
    void drawDrone();
    void drawGround();
    void drawAxes();
    void updateCamera();

    QOpenGLShaderProgram* m_program = nullptr;
    QOpenGLShaderProgram* m_lineProgram = nullptr;
    QOpenGLVertexArrayObject m_droneVao;
    QOpenGLBuffer m_droneVbo;
    QOpenGLVertexArrayObject m_groundVao;
    QOpenGLBuffer m_groundVbo;
    QMatrix4x4 m_projection;
    QMatrix4x4 m_view;

    QVector3D m_position{0, 0, 0};
    QQuaternion m_orientation{1, 0, 0, 0};
    std::array<float, 4> m_motorRpms{0, 0, 0, 0};

    // Camera
    QVector3D m_cameraPos{0, -10, 5};
    QVector3D m_cameraTarget{0, 0, 0};
    float m_cameraDistance = 10.0f;
    float m_cameraAzimuth = 0.0f;
    float m_cameraElevation = 30.0f;
    int m_cameraMode = 0;
    QPoint m_lastMousePos;

    struct Vertex {
        float x, y, z;
        float r, g, b, a;
    };
};

// ============================================================================
// Telemetry Plot Widget (Real-time graphs)
// ============================================================================
class TelemetryPlot : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    explicit TelemetryPlot(QWidget* parent = nullptr);
    ~TelemetryPlot() override;

    void addDataPoint(const QString& series, double value);
    void setTimeWindow(double seconds);
    double timeWindow() const { return m_timeWindow; }
    void setSeriesLabels(const QStringList& labels);
    QStringList seriesLabels() const { return m_labels; }

    // Test accessors
    bool hasSeries(const QString& series) const { return m_series.contains(series); }
    int seriesCount(const QString& series) const { return static_cast<int>(m_series.value(series).size()); }

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    void createShaders();
    void createGeometry();
    void drawGrid();
    void drawSeries();
    void drawLegend();

    QOpenGLShaderProgram* m_program = nullptr;
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vbo;
    QMatrix4x4 m_projection;

    struct DataPoint {
        double time;
        double value;
    };

    QMap<QString, QVector<DataPoint>> m_series;
    QStringList m_labels;
    double m_timeWindow = 10.0;  // seconds
    double m_maxTime = 0.0;
    QMap<QString, QColor> m_seriesColors;
};

// ============================================================================
// PID Tuning Panel Widget
// ============================================================================
class PidTuningPanel : public QWidget {
    Q_OBJECT
public:
    explicit PidTuningPanel(MavlinkInterface* mavlink, FirmwareInterface* firmware, QWidget* parent = nullptr);
    ~PidTuningPanel() override;

    void refreshFromMavlink();

signals:
    void parameterChanged(const QString& name, float value);

private slots:
    void onSpinBoxChanged();
    void onFetchAllParams();
    void onWriteAllParams();

private:
    void setupUi();
    void addPidGroup(const QString& title, const QStringList& paramNames, QVBoxLayout* parentLayout);
    QDoubleSpinBox* createSpinBox(const QString& paramName, float min, float max, float step);

    MavlinkInterface* m_mavlink = nullptr;
    FirmwareInterface* m_firmware = nullptr;

    QMap<QString, QDoubleSpinBox*> m_spinBoxes;
    QPushButton* m_fetchBtn = nullptr;
    QPushButton* m_writeBtn = nullptr;

    struct ParamInfo {
        QString name;
        float min = 0.0f;
        float max = 10.0f;
        float step = 0.01f;
    };
    QMap<QString, ParamInfo> m_paramInfo;
};

// ============================================================================
// Main Visualization Window
// ============================================================================
class VisualizationWindow : public QWidget {
    Q_OBJECT
public:
    explicit VisualizationWindow(physics::PhysicsEngine* physicsEngine,
                                 MavlinkInterface* mavlinkInterface = nullptr,
                                 FirmwareInterface* firmwareInterface = nullptr,
                                 QWidget* parent = nullptr);
    ~VisualizationWindow() override;

    void start(int updateRateHz = 60);
    void stop();

public slots:
    void onPhysicsUpdate();

private:
    void setupLayout();
    void updateWidgets();
    void setupPidTuningPanel();

    physics::PhysicsEngine* m_physicsEngine = nullptr;
    MavlinkInterface* m_mavlinkInterface = nullptr;
    FirmwareInterface* m_firmwareInterface = nullptr;
    QTimer* m_updateTimer = nullptr;
    double m_maxTime = 0.0;

    // Widgets
    AttitudeIndicator* m_attitudeIndicator = nullptr;
    std::array<MotorRpmGauge*, 4> m_motorGauges{};
    BatteryTelemetry* m_batteryTelemetry = nullptr;
    Drone3DView* m_drone3DView = nullptr;
    TelemetryPlot* m_telemetryPlot = nullptr;
    PidTuningPanel* m_pidTuningPanel = nullptr;

    // Layout
    QGridLayout* m_mainLayout = nullptr;
};

} // namespace simulation
} // namespace picolab