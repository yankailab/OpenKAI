#include "ClBase.h"

namespace kai
{

    ClBase::ClBase()
    {
    }

    ClBase::~ClBase()
    {
        clReleaseKernel(m_clKernel);
        clReleaseCommandQueue(m_clCmdQ);
        clReleaseProgram(m_clProgram);
        clReleaseContext(m_clContext);
    }

    bool ClBase::loadConfig(void)
    {
        IF_F(!this->Base::loadConfig());
        const json &config = *m_pJ;

        jKv(config, "fKernel", m_fKernel);
        jKv(config, "buildOpt", m_buildOpt);

        IF_F(!setupCL());
        IF_F(!setupKernel());

        return true;
    }

    bool ClBase::saveConfig(bool bExport)
    {
        IF_F(!Base::saveConfig(false));

        json &config = *m_pJ;
        config["fKernel"] = m_fKernel;
        config["buildOpt"] = m_buildOpt;

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool ClBase::link(InstanceMgr *pM)
    {
        IF_F(!this->Base::link(pM));

        // string n = "";
        // j.value("", n);
        // m_p = ( *)(pM->findModule(n));
        // IF_Fl(!m_p, n + ": not found");

        return true;
    }

    bool ClBase::check(void)
    {
        return true;
    }

    void ClBase::getPlatformInfo(void)
    {
        cl_uint platformNumber = 0;
        cl_platform_id platformIds[8];
        clGetPlatformIDs(8, platformIds, &platformNumber);

        char str[256];

        char string[256];
        cl_device_type type;
        cl_uint value;
        size_t sizes[3];
        cl_ulong ulvalue;
        for (int platformIdx = 0; platformIdx < platformNumber; platformIdx++)
        {
            sprintf(str, "platform idx : %d\n", platformIdx);
            LOG_I(str);

            cl_platform_id platform = platformIds[platformIdx];
            clGetPlatformInfo(platform, CL_PLATFORM_VENDOR, 256, string, nullptr);
            sprintf(str, "platform vendor : %s\n", string);
            LOG_I(str);

            clGetPlatformInfo(platform, CL_PLATFORM_NAME, 256, string, nullptr);
            sprintf(str, "platform name : %s\n", string);
            LOG_I(str);

            clGetPlatformInfo(platform, CL_PLATFORM_VERSION, 256, string, nullptr);
            sprintf(str, "platform version : %s\n", string);
            LOG_I(str);

            cl_uint deviceNumber = 0;
            cl_device_id deviceIds[8];
            clGetDeviceIDs(platform, CL_DEVICE_TYPE_ALL, 8, deviceIds, &deviceNumber);
            for (int deviceIdx = 0; deviceIdx < deviceNumber; deviceIdx++)
            {
                sprintf(str, "	device idx : %d\n", deviceIdx);
                LOG_I(str);

                cl_device_id device = deviceIds[deviceIdx];
                clGetDeviceInfo(device, CL_DEVICE_NAME, 256, string, nullptr);
                sprintf(str, "	device name : %s\n", string);
                LOG_I(str);

                clGetDeviceInfo(device, CL_DEVICE_TYPE, sizeof(cl_device_type), &type, nullptr);
                if (type == CL_DEVICE_TYPE_CPU)
                {
                    sprintf(str, "	device type : CPU\n");
                    LOG_I(str);
                }

                if (type == CL_DEVICE_TYPE_GPU)
                {
                    sprintf(str, "	device type : GPU\n");
                    LOG_I(str);
                }

                if (type == CL_DEVICE_TYPE_ACCELERATOR)
                {
                    sprintf(str, "	device type : ACCELERATOR\n");
                    LOG_I(str);
                }

                clGetDeviceInfo(device, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof(cl_uint), &value,
                                nullptr);
                sprintf(str, "	device max compute units : %d\n", value);
                LOG_I(str);

                clGetDeviceInfo(device, CL_DEVICE_MAX_WORK_ITEM_SIZES, sizeof(size_t) * 3, sizes,
                                nullptr);
                sprintf(str, "	device max work item sizes : [%d][%d][%d]\n", sizes[0], sizes[1],
                        sizes[2]);
                LOG_I(str);

                clGetDeviceInfo(device, CL_DEVICE_MAX_WORK_GROUP_SIZE, sizeof(cl_uint), &value,
                                nullptr);
                sprintf(str, "	device max work group size : %d\n", value);
                LOG_I(str);

                clGetDeviceInfo(device, CL_DEVICE_MAX_MEM_ALLOC_SIZE, sizeof(cl_ulong), &ulvalue,
                                nullptr);
                sprintf(str, "	device max mem alloc size : %d\n", ulvalue);
                LOG_I(str);

                clGetDeviceInfo(device, CL_DEVICE_MAX_CONSTANT_BUFFER_SIZE, sizeof(cl_ulong),
                                &ulvalue, nullptr);
                sprintf(str, "	device max constant buffer size : %d\n", ulvalue);
                LOG_I(str);
            }
        }
    }

    bool ClBase::setupCL(void)
    {
        cl_platform_id platform;
        cl_int result;

        result = clGetPlatformIDs(1, &platform, nullptr);
        IF_F(result != CL_SUCCESS);

        result = clGetDeviceIDs(platform, CL_DEVICE_TYPE_GPU, 1, &m_clDev, nullptr);
        IF_F(result != CL_SUCCESS);

        m_clContext = clCreateContext(m_pCLContextProps, 1, &m_clDev, nullptr, nullptr, &result);
        IF_F(result != CL_SUCCESS);

        m_clCmdQ = clCreateCommandQueueWithProperties(m_clContext, m_clDev, m_pCLQProp, &result);
        IF_F(result != CL_SUCCESS);

        return true;
    }

    bool ClBase::setupKernel(void)
    {
        FILE *fp = fopen(m_fKernel.c_str(), "r");
        IF_F(!fp);

        cl_int result;

        char *pSrc = static_cast<char *>(malloc(kClSourceBytes));
        size_t nSrc = fread(pSrc, 1, kClSourceBytes, fp);
        fclose(fp);

        m_clProgram = clCreateProgramWithSource(m_clContext, 1, const_cast<const char **>(&pSrc),
                                                static_cast<const size_t *>(&nSrc), &result);
        free(pSrc);
        IF_F(result != CL_SUCCESS);

        result = clBuildProgram(m_clProgram, 1, &m_clDev, m_buildOpt.c_str(), nullptr, nullptr);
        if (result == CL_SUCCESS)
        {
            m_clKernel = clCreateKernel(m_clProgram, m_kName.c_str(), &result);
            IF_F(result != CL_SUCCESS);

            return true;
        }

        LOG_E("clBuildProgram: " + i2str(result));

        size_t nLog;
        result =
            clGetProgramBuildInfo(m_clProgram, m_clDev, CL_PROGRAM_BUILD_LOG, 0, nullptr, &nLog);
        IF_F(result != CL_SUCCESS);

        char *pLog = static_cast<char *>(malloc(nLog));
        NULL_F(pLog);

        result =
            clGetProgramBuildInfo(m_clProgram, m_clDev, CL_PROGRAM_BUILD_LOG, nLog, pLog, nullptr);
        IF_F(result != CL_SUCCESS);

        fprintf(stderr, "clProgramBuild:\n%s\n", pLog);
        free(pLog);

        return false;
    }

}
