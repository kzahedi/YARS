#include <yars/util/Socket.h>
#include <yars/util/macros.h>
#include <yars/util/YarsErrorHandler.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#if !defined(_MSC_VER) && !defined(_WIN32)
#  include <poll.h>
#  include <sys/time.h>
#endif // _MSC_VER

#include <sstream>
#include <iostream>
#include <vector>

// Just required to put the bytes together again.
// It is not a real buffer size
#define __BUFFER_SIZE    8192

#define __DOUBLE_VALUE   'd'
#define __INTEGER_VALUE  'i'
#define __STRING_VALUE   's'

#define __DOUBLE_VECTOR  'D'
#define __INTEGER_VECTOR 'I'

// macOS does not know it, there it is an option of the socket
# ifndef MSG_NOSIGNAL
#  define MSG_NOSIGNAL 0
# endif

#define __HIGHEST_PORT   65535


using namespace std;

inline void __printBytes(char c)
{
  for(int i = 0; i < 8; i++)
  {
    if(0x01 & (c >> i))
    {
      std::cout << "1";
    }
    else
    {
      std::cout << "0";
    }
  }
  std::cout << std::endl;
}

Socket::Socket()
{
  _sock           = -1;
  _mysock         = -1;
  YarsErrorHandler::instance();
}

Socket::~Socket()
{
  close();
}

/** \brief What the operating system says about the last error
 **/
static string __reason(const string &what)
{
  return what + ": " + strerror(errno);
}

static void __setOptions(int sock)
{
  int flag = 1;
  if (setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (char *) &flag, sizeof(int)) < 0)
  {
    throw SocketException(__reason("Socket: cannot set TCP_NODELAY"));
  }
#ifdef SO_NOSIGPIPE
  // Otherwise the program ends without a word if it sends to somebody who is gone.
  setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, (char *) &flag, sizeof(int));
#endif
}

/** \brief Function for the client
 **/
void Socket::connect(const std::string host, const int port)
{
  struct hostent *h;

  close();

  if ((h = gethostbyname(host.c_str())) == NULL || h->h_addrtype != AF_INET)
  {
    throw SocketException("Socket::connect: cannot resolve the name of the host \"" + host + "\"");
  }

  memset(&_peer, 0, sizeof(_peer));
  _peer.sin_family = AF_INET;
  _peer.sin_port   = htons(port);
  memcpy(&_peer.sin_addr, h->h_addr_list[0], sizeof(_peer.sin_addr));

  if ((_sock = socket(AF_INET, SOCK_STREAM, 0)) < 0)
  {
    throw SocketException(__reason("Socket::connect: cannot create a socket"));
  }

  if (::connect(_sock, (struct sockaddr *) &_peer, sizeof(_peer)) < 0)
  {
    stringstream oss;
    oss << "Socket::connect: cannot connect to port " << port << " of " << host;
    string message = __reason(oss.str());
    close();
    throw SocketException(message);
  }

  __setOptions(_sock);
}


int Socket::accept(const int port)
{
  int p = port;

  close();

#if defined(_MSC_VER) || defined(_WIN32)
  cout << "Socket not yet implemented in Windows version" << endl;
  exit(-1);
#endif

  if ((_mysock = socket(AF_INET, SOCK_STREAM, 0)) < 0)
  {
    throw SocketException(__reason("Socket::accept: cannot create a socket"));
  }

  memset(&_peer, 0, sizeof(_peer));
  _peer.sin_family      = AF_INET;
  _peer.sin_addr.s_addr = htonl(INADDR_ANY);
  _peer.sin_port        = htons(p);

  while (::bind(_mysock, (struct sockaddr *) &_peer, sizeof(_peer)) < 0)
  {
    if (++p > __HIGHEST_PORT)
    {
      stringstream oss;
      oss << "Socket::accept: no free port from " << port << " to " << __HIGHEST_PORT;
      throw SocketException(__reason(oss.str()));
    }
    _peer.sin_port = htons(p);
  }

  if (listen(_mysock, 1) < 0) // only one connection on this port
  {
    throw SocketException(__reason("Socket::accept: cannot listen"));
  }

  // Said only now, so that a client that reads it can connect at once.
  cout << "  --> port " << p << " opened" << endl;

  do { _sock = ::accept(_mysock, NULL, NULL); } // ::accept != Socket::accept
  while (_sock < 0 && (errno == EINTR || errno == ECONNABORTED));
  if (_sock < 0)
  {
    throw SocketException(__reason("Socket::accept: cannot take the client"));
  }

  __setOptions(_sock);
  return p;
}

bool Socket::readable(int milliseconds) const
{
  struct pollfd p;
  p.fd      = _sock;
  p.events  = POLLIN;
  p.revents = 0;
  int r;
  do { r = poll(&p, 1, milliseconds); }
  while (r < 0 && errno == EINTR);
  return r != 0;
}

void Socket::__send(const char *bytes, size_t n) const
{
  if (_sock == -1) throw SocketException("there is no connection");
  while (n > 0)
  {
    ssize_t r = ::send(_sock, bytes, n, MSG_NOSIGNAL);
    if (r < 0)
    {
      if (errno == EINTR) continue;
      if (errno == EPIPE || errno == ECONNRESET)
      {
        throw SocketClosed("the other side closed the connection before it got its answer");
      }
      throw SocketException(__reason("cannot send"));
    }
    bytes += r;
    n     -= r;
  }
}

void Socket::__receive(char *bytes, size_t n) const
{
  if (_sock == -1) throw SocketException("there is no connection");
  while (n > 0)
  {
    ssize_t r = recv(_sock, bytes, n, 0);
    if (r == 0 || (r < 0 && errno == ECONNRESET))
    {
      throw SocketClosed("the other side closed the connection");
    }
    if (r < 0)
    {
      if (errno == EINTR) continue;
      throw SocketException(__reason("cannot receive"));
    }
    bytes += r;
    n     -= r;
  }
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// BUFFER
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// BUFFER - SEND
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator<<(const Buffer &b) const
{
  std::vector<char> buf(b.size() + 1);
  buf[0] = b.label;

  for(unsigned int i = 0; i < b.size(); i++)
  {
    buf[1 + i] = b[i];
  }

  __send(buf.data(), buf.size());

  return *this;
}

////////////////////////////////////////////////////////////////////////////////
// BUFFER - RECEIVE
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator>>(Buffer &b) const
{
  b.resize(0);
  char buf[__BUFFER_SIZE];
  char type[1];
  char sizeBytes[4];
  int number       = 0; // of the values that follow
  size_t valueSize = 0;

  __receive(type, 1);
  ((Socket*)this)->__check(b.label, type[0]);

  switch(type[0])
  {
    case __STRING_VALUE:   valueSize = 1;              break;
    case __INTEGER_VECTOR: valueSize = sizeof(int);    break;
    case __DOUBLE_VECTOR:  valueSize = sizeof(double); break;
    case __INTEGER_VALUE:  valueSize = sizeof(int);    break;
    case __DOUBLE_VALUE:   valueSize = sizeof(double); break;
  }

  if(type[0] == __INTEGER_VALUE || type[0] == __DOUBLE_VALUE)
  {
    number = 1;
  }
  else
  {
    __receive(sizeBytes, 4);
    for(int i = 0; i < 4; i++) b.push_back(sizeBytes[i]);
    ((Socket*)this)->__coneverToInt(sizeBytes, &number);
    if(number < 0)
    {
      stringstream oss;
      oss << "received the impossible length " << number;
      throw SocketException(oss.str());
    }
  }

  size_t missing = number * valueSize;
  while(missing > 0)
  {
    size_t toread = MIN(missing, (size_t)__BUFFER_SIZE);
    __receive(buf, toread);
    b.insert(b.end(), buf, buf + toread);
    missing -= toread;
  }

  return *this;
}



////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// DOUBLE
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// DOUBLE - SEND
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator<<(const double &d) const
{
  Buffer b;
  b.resize(0);
  b.label = __DOUBLE_VALUE;
  ((Socket*)this)->__writeDouble(&b, d);
  *this << b;
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
// DOUBLE - RECEIVE
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator>>(double& d) const
{
  d = 0;
  int size = sizeof(double);
  Buffer b;
  b.resize(size);
  b.label = __DOUBLE_VALUE;
  *this >> b;
  ((Socket*)this)->__readDouble(&d, b, 0);
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// INTEGER
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// INTEGER - SEND
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator<<(const int &i) const
{
  Buffer b;
  b.label = __INTEGER_VALUE;
  b.resize(0);
  ((Socket*)this)->__writeInteger(&b, i);
  *this << b;
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
// INTEGER - RECEIVE
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator>>(int& i) const
{
  i = 0;
  int size = sizeof(int);
  Buffer b;
  b.label = __INTEGER_VALUE;
  b.resize(size);
  *this >> b;
  ((Socket*)this)->__readInteger(&i, b, 0);
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// STRING
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// STRING - SEND
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator<<(const std::string& s) const
{
  Buffer b;
  b.resize(0);
  b.label = __STRING_VALUE;
  ((Socket*)this)->__writeInteger(&b, (int)s.length());
  for(unsigned int i = 0; i < s.length(); i++)
  {
    b.push_back(s[i]);
  }
  *this << b;
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
// STRING - RECEIVE
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator>>(std::string& s) const
{
  s = "";
  Buffer b;
  b.resize(0);
  b.label = __STRING_VALUE;
  *this >> b;

  stringstream oss;
  int size = 0;
  ((Socket*)this)->__readInteger(&size, b, 0);
  for(unsigned int i = sizeof(int); i < b.size(); i++)
  {
    oss << b[i];
  }
  s = oss.str();
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// VECTOR OF INTEGERS
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// VECTOR OF INTEGERS - SEND
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator<<(const std::vector<int>& v) const
{
  Buffer b;
  b.label = __INTEGER_VECTOR;
  b.resize(0);
  int s = (int)v.size();
  ((Socket*)this)->__writeInteger(&b, s);

  for(std::vector<int>::const_iterator i = v.begin(); i != v.end(); i++)
  {
    int value = *i;
    ((Socket*)this)->__writeInteger(&b, value);
  }
  *this << b;
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
// VECTOR OF INTEGERS - RECEIVE
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator>>(std::vector<int>& v) const
{
  v.clear();
  Buffer b;
  b.label = __INTEGER_VECTOR;
  b.resize(0);
  int vectorSize = 0;

  *this >> b;

  ((Socket*)this)->__readInteger(&vectorSize, b, 0);

  for(int i = 0; i < vectorSize; i++)
  {
    int value = 0;
    ((Socket*)this)->__readInteger(&value, b, (i+1) * sizeof(int));
    v.push_back(value);
  }
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// VECTOR OF DOUBLES
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// VECTOR OF DOUBLES - SEND
////////////////////////////////////////////////////////////////////////////////
const Socket& Socket::operator<<(const std::vector<double>& v) const
{
  Buffer b;
  b.label = __DOUBLE_VECTOR;
  b.resize(0);
  int s = (int)v.size();

  ((Socket*)this)->__writeInteger(&b, s);

  for(std::vector<double>::const_iterator i = v.begin(); i != v.end(); i++)
  {
    double value = *i;
    ((Socket*)this)->__writeDouble(&b, value);
  }
  *this << b;
  return *this;
}


////////////////////////////////////////////////////////////////////////////////
// VECTOR OF DOUBLES - RECEIVE
////////////////////////////////////////////////////////////////////////////////

const Socket& Socket::operator>>(std::vector<double>& v) const
{
  v.clear();
  Buffer b;
  b.label = __DOUBLE_VECTOR;
  b.resize(0);

  *this >> b;

  int vectorSize = 0;

  ((Socket*)this)->__readInteger(&vectorSize, b, 0);

  for(int i = 0; i < vectorSize; i++)
  {
    double value = 0;
    ((Socket*)this)->__readDouble(&value, b, i * sizeof(double) + sizeof(int));
    v.push_back(value);
  }
  return *this;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// Buffer access functions
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void Socket::__writeDouble(Buffer *b, double d)
{
  char *x_ptr=reinterpret_cast<char*>(&d);
  for(unsigned int count = 0;count < sizeof(double); count++)
  {
    b->push_back(*(x_ptr+count));
  }
}

void Socket::__readDouble(double *d, Buffer b, int startIndex)
{
  *d = 0;
  char *x_ptr=reinterpret_cast<char *>(d);
  for(int count = sizeof(double)-1; count >= 0; count--)
  {
    *(x_ptr+count)|=b[startIndex + count];
  }
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void Socket::__writeInteger(Buffer *b, int i)
{
  char *x_ptr=reinterpret_cast<char*>(&i);
  for(unsigned int count = 0; count < sizeof(int); count++)
  {
    b->push_back(*(x_ptr+count));
  }
}

void Socket::__readInteger(int *i, Buffer b, int startIndex)
{
  *i = 0;
  char *x_ptr=reinterpret_cast<char *>(i);
  for(int count = sizeof(int)-1; count >= 0; count--)
  {
    *(x_ptr+count)|=b[startIndex + count];
  }
}

void Socket::__coneverToInt(char *c, int *i)
{
  *i = 0;
  char *x_ptr=reinterpret_cast<char *>(i);
  for(int count = sizeof(int)-1; count >= 0; count--)
  {
    *(x_ptr+count)|=c[count];
  }
}

void Socket::__check(const char a, const char b)
{
  if(a == b) return; // everything ok
  stringstream oss;
  oss << "awaited ";
  switch(a)
  {
    case __DOUBLE_VALUE:
      oss << "<double value> '"    << __DOUBLE_VALUE   << "'";
      break;
    case __INTEGER_VALUE:
      oss << "<integer value> '"  << __INTEGER_VALUE  << "'";
      break;
    case __STRING_VALUE:
      oss << "<string value> '"   << __STRING_VALUE   << "'";
      break;
    case __DOUBLE_VECTOR:
      oss << "<double vector> '"   << __DOUBLE_VECTOR  << "'";
      break;
    case __INTEGER_VECTOR:
      oss << "<integer vector> '" << __INTEGER_VECTOR << "'";
      break;
    default:
      oss << "<unknown \"" << (int)a << "\">";
      break;
  }
  oss << " but received ";
  switch(b)
  {
    case __DOUBLE_VALUE:
      oss << "<double value> '"    << __DOUBLE_VALUE   << "'";
      break;
    case __INTEGER_VALUE:
      oss << "<integer value> '"  << __INTEGER_VALUE  << "'";
      break;
    case __STRING_VALUE:
      oss << "<string value> '"   << __STRING_VALUE   << "'";
      break;
    case __DOUBLE_VECTOR:
      oss << "<double vector> '"   << __DOUBLE_VECTOR  << "'";
      break;
    case __INTEGER_VECTOR:
      oss << "<integer vector> '" << __INTEGER_VECTOR << "'";
      break;
    default:
      oss << "<unknown \"" << (int)b << "\">";
      break;
  }
  throw SocketException(oss.str());
}

void Socket::close()
{
#if defined(_MSC_VER) || defined(_WIN32)
  if(_sock   != -1) closesocket(_sock);
  if(_mysock != -1) closesocket(_mysock);
#else
  if(_sock   != -1) ::close(_sock);
  if(_mysock != -1) ::close(_mysock);
#endif

  _sock   = -1;
  _mysock = -1;
}
