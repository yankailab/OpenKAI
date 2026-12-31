#include "Instance/InstanceMgr.h"

#include <csignal>

using kai::InstanceMgr;
using std::string;

static volatile std::sig_atomic_t stopRequested = 0;

void signalHandler(int signal)
{
	// Defer cleanup to the main thread; it is not signal-safe.
	stopRequested = signal;
}

int main(int argc, char *argv[])
{
	if (argc < 2)
	{
		printf("Usage: ./OpenKAI [JSON file]\n");
		return 0;
	}

	string argStr(argv[1]);
	if (argStr == "-h" || argStr == "--help")
	{
		printf("Usage: ./OpenKAI [JSON file]\n");
		return 0;
	}

	printf("Using JSON file: %s\n", argStr.c_str());

	InstanceMgr *pMgr = new InstanceMgr();
	if (pMgr == nullptr)
	{
		goto exit;
	}

	signal(SIGINT, signalHandler);
	signal(SIGTERM, signalHandler);

#ifdef USE_GLOG
	FLAGS_logtostderr = 1;
	google::InitGoogleLogging(argv[0]);
#endif

	if (!pMgr->loadJsonFiles(argStr))
	{
		printf("JSON file parse failed: %s\n", argStr.c_str());
		goto exit;
	}

	if (!pMgr->bStdErr())
	{
		freopen("/dev/null", "w", stderr);
	}

	if (stopRequested || !pMgr->createAll())
	{
		goto exit;
	}

	if (stopRequested || !pMgr->initAll())
	{
		goto exit;
	}

	if (stopRequested || !pMgr->linkAll())
	{
		goto exit;
	}

	if (stopRequested || !pMgr->startAll())
	{
		goto exit;
	}

	while (!stopRequested && !pMgr->bComplete())
	{
		sleep(1);
	}

	exit:
	if (pMgr)
	{
		pMgr->stopAll();
		delete pMgr;
	}

	if (stopRequested)
	{
		printf("\n%s\n", stopRequested == SIGTERM ? "SIGTERM" : "SIGINT");
	}
	return 0;
}
