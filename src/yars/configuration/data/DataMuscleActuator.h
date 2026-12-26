#ifndef __DATA_MUSCLE_H__
#define __DATA_MUSCLE_H__

#include <yars/configuration/data/DataActuator.h>
#include <yars/configuration/data/DataNoise.h>
#include <yars/configuration/data/DataFilter.h>
#include <yars/configuration/data/DataObjects.h>
#include <yars/types/Domain.h>
#include <yars/types/Pose.h>
#include <yars/util/Mapping.h>
#include <yars/util/PID.h>
#include <yars/util/noise/Noise.h>

#include <pthread.h>

#include <memory>

#define YARS_STRING_MUSCLE (char *)"muscle"
#define YARS_STRING_MUSCLE_DEFINITION (char *)"muscle_definition"

class MuscleParameter
{
public:
  MuscleParameter()
  {
    optimalLength = 0.0;
    maxVelocity = 0.0;
    N = -1.0;
    K = -1.0;
    w = -1.0;
    c = -1.0;
    maxForce = -1.0;
    useLengthComponent = false;
    useVelocityComponent = false;
    softnessDir = -1.0;
    restitutionDir = -1.0;
    dampingDir = -1.0;
    softnessLim = -1.0;
    restitutionLim = -1.0;
    dampingLim = -1.0;
    softnessOrtho = -1.0;
    restitutionOrtho = -1.0;
    dampingOrtho = -1.0;
  }

  MuscleParameter &operator=(const MuscleParameter &p)
  {
    optimalLength = p.optimalLength;
    maxVelocity = p.maxVelocity;
    N = p.N;
    K = p.K;
    w = p.w;
    c = p.c;
    maxForce = p.maxForce;
    useLengthComponent = p.useLengthComponent;
    useVelocityComponent = p.useVelocityComponent;
    softnessDir = p.softnessDir;
    restitutionDir = p.restitutionDir;
    dampingDir = p.dampingDir;
    softnessLim = p.softnessLim;
    restitutionLim = p.restitutionLim;
    dampingLim = p.dampingLim;
    softnessOrtho = p.softnessOrtho;
    restitutionOrtho = p.restitutionOrtho;
    dampingOrtho = p.dampingOrtho;

    return *this;
  };

  double optimalLength;
  double maxVelocity;
  double N;
  double K;
  double w;
  double c;
  double maxForce;
  bool useLengthComponent;
  bool useVelocityComponent;
  double softnessDir;
  double restitutionDir;
  double dampingDir;
  double softnessLim;
  double restitutionLim;
  double dampingLim;
  double softnessOrtho;
  double restitutionOrtho;
  double dampingOrtho;
};

class DataMuscleActuator : public DataActuator
{
public:
  DataMuscleActuator(DataNode *parent);
  ~DataMuscleActuator();

  void add(DataParseElement *element);

  string name();
  string source();
  string destination();
  Domain deflection();
  Pose pose();
  Domain mapping();
  DataNoise *noise();
  DataFilter *filter();
  MuscleParameter parameter();
  string mode();
  string type();
  void setPosition(P3D position);

  void setName(string name);
  void setVisualise(bool visualise);
  void setFriction(double friction);
  void setErp(double erp);
  void setCfm(double cfm);

  double velocity();
  double force();
  void setVelocity(double v);
  void setForce(double f);
  double internalValue(int index);
  double externalValue(int index);
  void setInternalValue(int index, double v);
  void setExternalValue(int index, double v);
  void setDesiredValue(int index, double v);
  double getInternalDesiredValue(int index);
  double getExternalDesiredValue(int index);
  double getCurrentTransitionalVelocity();
  void setCurrentTransitionalVelocity(double v);

  double getAppliedForce(int index);
  double getAppliedVelocity(int index);
  void setAppliedForceAndVelocity(int index, double force, double velocity);

  double friction();

  Domain getInternalDomain(int index);
  Domain getExternalDomain(int index);
  bool isActive(int index);

  double lengthComponentW();
  double lengthComponentC();
  double lengthComponentOptimalLength();
  bool lengthComponentUse();

  double velocityComponentN();
  double velocityComponentK();
  double velocityComponentMaxVelocity();
  double erp();
  double cfm();
  bool velocityComponentUse();

  void setLengthComponent(double fl);
  void setVelocityComponent(double fv);
  void setMuscleLength(double l);
  void setMuscleVelocity(double v);

  double getVelocityComponent();
  double getLengthComponent();
  double getMuscleLength();
  double getMuscleVelocity();

  P3D getMusclePosition();
  ::Quaternion getMuscleQuaternion();
  void setMusclePosition(P3D p);
  void setMuscleQuaternion(::Quaternion q);

  void keepForView();

  int dimension() { return 1; }

  bool isDeflectionSet();
  void applyOffset(Pose offset);

  string texture(int index);
  void setTexture(int index, string texture);


  bool useMuscleVisualisation();

  DataObject *sourceAnchor();
  DataObject *destinationAnchor();

  DataActuator *sourceConnector();
  DataActuator *destinationConnector();

  DataMuscleActuator *_copy();

  bool useGlobalCoordinateSystemSrc();
  bool useGlobalCoordinateSystemDst();

private:
  void __close();
  void __setMapping();

  DataFilter *_filter;
  std::unique_ptr<DataNoise> _noise;
  Domain _deflection;
  Domain _mapping;
  MuscleParameter _parameter;
  bool _deflectionSet;
  string _destination;
  string _name;
  string _source;

  double _internalValue;
  double _externalValue;
  double _desiredValue;
  double _desiredExValue;
  Mapping _internalExternalMapping;
  Domain _internalDomain;
  Domain _externalDomain;
  Noise *_n;
  double _currentTransitionalVelocity;
  double _appliedForce;
  double _appliedVelocity;
  Pose _srcOffset;
  bool _srcOffsetInWorldCoordinates;
  Pose _dstOffset;
  bool _dstOffsetInWorldCoordinates;
  bool _visualise = false;
  pthread_mutex_t _mutex = PTHREAD_MUTEX_INITIALIZER;
  DataObject *_srcObject = NULL;
  DataObject *_dstObject = NULL;
  DataActuator *_srcConnector;
  DataActuator *_dstConnector;
  bool _parsingSourceAnchor;
  bool _parsingDestinationAnchor;
  double _friction = 0.0;

  double _lengthComponentW = 0.0;
  double _lengthComponentC = 0.0;
  double _lengthComponentOptimalLength = 0.0;
  bool _lengthComponentUse = false;

  double _velocityComponentN = 0.0;
  double _velocityComponentK = 0.0;
  double _velocityComponentMaxVelocity = 0.0;
  bool _velocityComponentUse = false;

  double _erp = 0.0;
  double _cfm = 0.0;

  double _fl;
  double _fv;
  double _muscleLength = 0.0;
  double _muscleVelocity = 0.0;

  bool _visualiseMuscle;

  vector<string> _texture;

  P3D _musclePosition;
  ::Quaternion _muscleOrientation;

  double _viewDesiredExValue = 0.0;
  double _viewMuscleLength = 0.0;
  P3D _viewMusclePosition;
  ::Quaternion _viewMuscleOrientation;

  bool _srcGlobal;
  bool _dstGlobal;
};

#endif // __DATA_MUSCLE_H__
