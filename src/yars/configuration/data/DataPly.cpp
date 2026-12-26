#include "DataPly.h"
#include <yars/configuration/data/ViewCopy.h>
#include "DataBinding.h"
#include "DataPoseFactory.h"
#include "DataMeshVisualisation.h"


# define YARS_STRING_POSE                   (char*)"pose"
# define YARS_STRING_NAME                   (char*)"name"
# define YARS_STRING_POSE_DEFINITION        (char*)"pose_definition"
# define YARS_STRING_VISUALISE              (char*)"visualise"
# define YARS_STRING_CONVEX                 (char*)"convex"
# define YARS_STRING_SOFT                   (char*)"soft"
# define YARS_STRING_TEXTURE                (char*)"texture"
# define YARS_STRING_VISUALISATION          (char*)"visualisation"
# define YARS_STRING_VISUALISATION_OPTION_1 (char*)"moption1"
# define YARS_STRING_VISUALISATION_OPTION_2 (char*)"moption2"

DataPly::DataPly(DataNode *parent)
  : DataObject(parent, DATA_OBJECT_PLY)
{
  _isConvex         = false;
  _isSoft           = false;
  _numberOfVertices = 0;
  _parameters       = new DataSoftBodyParameters(this);
  pthread_mutexattr_t pthread_mutexattr_default;
  pthread_mutexattr_init(&pthread_mutexattr_default);
  pthread_mutex_init(&_mutex, &pthread_mutexattr_default);
}

DataPly::~DataPly()
{
  pthread_mutex_destroy(&_mutex);
  delete _parameters;
}

namespace
{
// Attribute binding table for the ply's own opening tag. Child-element
// dispatch (pose/physics/soft-body-parameters/texture/mesh) stays
// hand-written below.
const std::vector<yars::AttributeBinding> &plyAttributeBindings()
{
  static const std::vector<yars::AttributeBinding> bindings = {
      {YARS_STRING_NAME,
       [](DataNode *self, const std::string &value)
       { static_cast<DataPly *>(self)->setName(value); },
       /*required=*/false, /*defaultValue=*/nullptr},
      {YARS_STRING_VISUALISE,
       [](DataNode *self, const std::string &value)
       { static_cast<DataPly *>(self)->setVisualise(value == "true"); },
       /*required=*/false, /*defaultValue=*/nullptr},
      {YARS_STRING_FILE_NAME,
       [](DataNode *self, const std::string &value)
       { static_cast<DataPly *>(self)->setFilename(value); },
       /*required=*/false, /*defaultValue=*/nullptr},
      {YARS_STRING_CONVEX,
       [](DataNode *self, const std::string &value)
       { static_cast<DataPly *>(self)->setConvex(value == "true"); },
       /*required=*/false, /*defaultValue=*/nullptr},
      {YARS_STRING_SOFT,
       [](DataNode *self, const std::string &value)
       { static_cast<DataPly *>(self)->setSoft(value == "true"); },
       /*required=*/false, /*defaultValue=*/nullptr},
  };
  return bindings;
}
} // namespace

void DataPly::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_OBJECT_PLY)) current = parent;

  if(element->opening(YARS_STRING_OBJECT_PLY))
  {
    yars::applyAttributes(this, element, plyAttributeBindings());
  }

  if(element->opening(YARS_STRING_POSE))    DataPoseFactory::set(_pose,       element);
  if(element->opening(YARS_STRING_TEXTURE)) element->set(YARS_STRING_NAME, _texture);

  if(element->opening(YARS_STRING_PHYSICS))
  {
    _physics->add(element);
    current = _physics;
  }

  if(element->opening(YARS_STRING_SOFT_BODY_PARAMETER))
  {
    _parameters->add(element);
    current = _parameters;
  }

  if(element->opening(YARS_STRING_OBJECT_MESH_VISUALISATION))
  {
    DataMeshVisualisation *mesh = new DataMeshVisualisation(this);
    _meshes.push_back(mesh);
    current = mesh;
    mesh->add(element);
  }

}

DataPly* DataPly::_copy()
{
  DataPly *copy   = new DataPly(NULL);
  copy->_filename = _filename;
  copy->_pose     = _pose;
  copy->_texture  = _texture;
  copy->_name     = _name;
  copy->_isConvex = _isConvex;
  copy->_isSoft   = _isSoft;
  copy->_physics  = _physics->copy();
  copy->_parameters->resetTo(_parameters);
  for(int m = 0; m < _meshes.size(); m++) copy->_meshes.push_back(_meshes[m]->copy());;
  return copy;
}

void DataPly::_resetTo(const DataObject *other)
{
  DataPly *ply = (DataPly*)other;
  _pose    = ply->_pose;
}

string DataPly::texture()
{
  return _texture;
}

string DataPly::filename()
{
  return _filename;
}

bool DataPly::isConvex()
{
  return _isConvex;
}

bool DataPly::isSoft()
{
  return _isSoft;
}

void DataPly::setFilename(string filename)
{
  _filename = filename;
}

void DataPly::setConvex(bool isConvex)
{
  _isConvex = isConvex;
}

void DataPly::setSoft(bool isSoft)
{
  _isSoft = isSoft;
}

void DataPly::setNumberOfVertices(int n)
{
  _numberOfVertices = n;
  _vertices.resize(n);
}

void DataPly::setNumberOfNormals(int n)
{
  _numberOfNormals = n;
  _normals.resize(n);
}

void DataPly::setNumberOfIndices(int n)
{
  _numberOfIndices = n;
  _indices.resize(n);
}

void DataPly::setVertex(int i, double x, double y, double z)
{
  _vertices[i].x = x;
  _vertices[i].y = y;
  _vertices[i].z = z;
}

void DataPly::setNormal(int i, double x, double y, double z)
{
  _normals[i].x = x;
  _normals[i].y = y;
  _normals[i].z = z;
}

vector<P3D>::const_iterator DataPly::v_begin()
{
  return _vertices.begin();
}

vector<P3D>::const_iterator DataPly::v_end()
{
  return _vertices.end();
}

vector<P3D>::const_iterator DataPly::n_begin()
{
  return _normals.begin();
}

vector<P3D>::const_iterator DataPly::n_end()
{
  return _normals.end();
}

vector<int>::const_iterator DataPly::i_begin()
{
  return _indices.begin();
}

vector<int>::const_iterator DataPly::i_end()
{
  return _indices.end();
}

P3D DataPly::vertex(int index)
{
  if(ViewCopy::inUse()) return _viewVertices[index];
  return _vertices[index];
}

P3D DataPly::normal(int index)
{
  if(ViewCopy::inUse()) return _viewNormals[index];
  return _normals[index];
}

void DataPly::setIndex(int i, int index)
{
  _indices[i] = index;
}

int DataPly::v_size()
{
  if(ViewCopy::inUse()) return _viewVertices.size();
  return _vertices.size();
}

int DataPly::index(int index)
{
  if(ViewCopy::inUse()) return _viewIndices[index];
  return _indices[index];
}

void DataPly::keepForView()
{
  DataObject::keepForView();
  if(!_isSoft) return; // the others are drawn from their file
  _viewVertices = _vertices;
  _viewNormals  = _normals;
  _viewIndices  = _indices;
}

// The copy belongs to the window alone. With the lock, the simulation would wait for the drawing.
void DataPly::lock()
{
  if(ViewCopy::inUse()) return;
  pthread_mutex_lock(&_mutex);
}

void DataPly::unlock()
{
  if(ViewCopy::inUse()) return;
  pthread_mutex_unlock(&_mutex);
}

DataSoftBodyParameters* DataPly::parameter()
{
  return _parameters;
}
