#ifndef OPENKAI_BASE_PLATFORM_H
#define OPENKAI_BASE_PLATFORM_H

#include <arpa/inet.h>
#include <algorithm>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstdarg>
#include <cstdlib>
#include <curses.h>
#include <deque>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fstream>
#include <functional>
#include <float.h>
#include <getopt.h>
#include <iosfwd>
#include <iostream>
#include <iomanip>
#include <list>
#include <limits.h>
#include <memory>
#include <netdb.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <queue>
#include <random>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string>
#include <string.h>
#include <sstream>
#include <stdio.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/mount.h>
#include <time.h>
#include <termios.h>
#include <utility>
#include <unistd.h>
#include <vector>
#include <uuid/uuid.h>

// SensorFusion calls sqrt unqualified and needs the float overload.
using std::sqrt;

namespace kai
{
	using std::string;
	using std::vector;
}


#endif
