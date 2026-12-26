set(CFG_SRC YarsConfiguration.cpp
            container/KeyboardShortcut.cpp
            container/KeyboardShortcuts.cpp
            container/ConfigurationContainer.cpp
            container/ProgramOptionsConfiguration.cpp
            ProgramOptions.cpp

            data/Data.cpp
            data/DataActuator.cpp
            data/DataActuatorFactory.cpp
            data/DataBinding.cpp
            data/DataBox.cpp
            data/DataCamera.cpp
            data/DataCameraConfig.cpp
            data/DataCapsule.cpp
            data/DataCenterOrbitCam.cpp
            data/DataComment.cpp
            data/DataComposite.cpp
            data/DataConstraints.cpp
            data/DataController.cpp
            data/DataCylinder.cpp
            data/DataEnvironment.cpp
            data/DataFilter.cpp
            data/DataFixedActuator.cpp
            data/DataFollowables.cpp
            data/DataGenericActuator.cpp
            data/DataGenericActuatorSensor.cpp
            data/DataGenericAmbientLightSensor.cpp
            data/DataGenericBinaryContactSensor.cpp
            data/DataGenericCameraSensor.cpp
            data/DataGenericDeflectionSensor.cpp
            data/DataGenericFeedbackSensor.cpp
            data/DataMuscleSensor.cpp
            data/DataGenericInternalEnergySensor.cpp
            data/DataGenericLightDependentResistorSensor.cpp
            data/DataGenericOrientationSensor.cpp
            data/DataGenericPositionSensor.cpp
            data/DataGenericProximitySensor.cpp
            data/DataGenericSignalSensor.cpp
            data/DataGenericVelocitySensor.cpp
            data/DataMuscleSensor.cpp
            data/DataGuide.cpp
            data/DataHingeActuator.cpp
            data/DataPointLightSource.cpp
            data/DataAmbientLight.cpp
            data/DataLogging.cpp
            data/DataLoggingActuator.cpp
            data/DataLoggingBlender.cpp
            data/DataLoggingConsole.cpp
            data/DataLoggingController.cpp
            data/DataLoggingFile.cpp
            data/DataLoggingCSV.cpp
            data/DataLoggingGnuplot.cpp
            data/DataLoggingModule.cpp
            data/DataLoggingObject.cpp
            data/DataLoggingSelforg.cpp
            data/DataLoggingSensor.cpp
            data/DataNode.cpp
            data/DataNoise.cpp
            data/DataObject.cpp
            data/DataObjectFactory.cpp
            data/DataObjectAngularVelocitySensor.cpp
            data/DataObjectVelocitySensor.cpp
            data/DataOffsetCam.cpp
            data/DataOrbitCam.cpp
            data/DataParameter.cpp
            data/DataParseAttribute.cpp
            data/DataParseElement.cpp
            data/DataPhysicsParameter.cpp
            data/DataRecording.cpp
            data/DataRobot.cpp
            data/DataRobotSimulationDescription.cpp
            data/DataRobots.cpp
            data/DataScreen.cpp
            data/DataScreens.cpp
            data/DataSensor.cpp
            data/DataSensorFactory.cpp
            data/DataSharpDM2Y3A003K0FSensor.cpp
            data/DataSharpGP2D12_37Sensor.cpp
            data/DataSignalKeyboard.cpp
            data/DataSignalPeriodic.cpp
            data/DataSignalTriggered.cpp
            data/DataSignals.cpp
            data/DataSimulator.cpp
            data/DataSliderActuator.cpp
            data/DataMuscleActuator.cpp
            data/DataSphere.cpp
            data/DataTrace.cpp
            data/DataTraceLine.cpp
            data/DataTracePoint.cpp
            data/DataTraces.cpp
            data/ViewCopy.cpp
            data/XmlChangeLog.cpp
            data/XmlChangeLogEntry.cpp
            data/DataPly.cpp
            data/DataMeshVisualisation.cpp
            data/DataSoftBodyParameters.cpp

            json/JsonCheck.cpp
            json/JsonParser.cpp
            ${CMAKE_CURRENT_BINARY_DIR}/ConfigSchema.cpp
            )

# YARS checks configs with the same schema that editors use. It is compiled
# in, so that the binary needs no further file.
set(YARS_CONFIG_SCHEMA_FILE ${PROJECT_SOURCE_DIR}/schema/yars-config.schema.json)
file(READ ${YARS_CONFIG_SCHEMA_FILE} YARS_CONFIG_SCHEMA)
configure_file(json/ConfigSchema.cpp.in ConfigSchema.cpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${YARS_CONFIG_SCHEMA_FILE})

add_library(YarsConfiguration ${LIBRARY_TYPE} ${CFG_SRC})

target_link_libraries(YarsConfiguration
  PRIVATE
    CLI11::CLI11
    YarsUtil
)

# Ensure proper C++ standard for this target
target_compile_features(YarsConfiguration PRIVATE cxx_std_20)