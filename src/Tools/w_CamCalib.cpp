#include "w_CamCalib.h"

namespace kai
{

    w_CamCalib::w_CamCalib()
    {
        m_vChessBoardSize = Vector2i(9, 6);
    }

    w_CamCalib::~w_CamCalib()
    {
    }

    bool w_CamCalib::loadConfig(void)
    {
        IF_F(!this->w_ModuleBase::loadConfig());
        const json &config = *m_pJ;

        jKv(config, "path", m_path);
        jKv<int>(config, "vChessBoardSize", m_vChessBoardSize);
        jKv(config, "squareSize", m_squareSize);

        return true;
    }

    bool w_CamCalib::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        json &config = *m_pJ;
        config["path"] = m_path;
        config["vChessBoardSize"] = {m_vChessBoardSize.x(), m_vChessBoardSize.y()};
        config["squareSize"] = m_squareSize;

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_CamCalib::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool w_CamCalib::calibRGB(const char *pPath)
    {
        vector<vector<Point3f>> vvPobj; // 3D points for each checkerboard image
        vector<vector<Point2f>> vvPimg; // 2D points for each checkerboard image
        vector<Point3f> vObj;           // world coordinates for 3D points

        for (int i = 0; i < m_vChessBoardSize.x(); i++)
        {
            for (int j = 0; j < m_vChessBoardSize.y(); j++)
            {
                vObj.push_back(cv::Point3f(j * m_squareSize, i * m_squareSize, 0));
            }
        }

        vector<cv::String> vImgs;
        string path(pPath);
        cv::glob(path, vImgs);

        Mat image;
        Mat mGray;
        // vector to store the pixel coordinates of detected checker board corners
        vector<Point2f> vPcorner;
        bool bSuccess;

        for (size_t imageIdx = 0; imageIdx < vImgs.size(); imageIdx++)
        {
            image = imread(vImgs[imageIdx]);
            cv::cvtColor(image, mGray, cv::COLOR_BGR2GRAY);

            // If desired number of corners are found in the image then bSuccess = true
            bSuccess = cv::findChessboardCorners(mGray,
                cv::Size(m_vChessBoardSize.y(), m_vChessBoardSize.x()), vPcorner,
                cv::CALIB_CB_ADAPTIVE_THRESH | cv::CALIB_CB_FAST_CHECK |
                    cv::CALIB_CB_NORMALIZE_IMAGE);
            if (bSuccess)
            {
                TermCriteria criteria(TermCriteria::EPS | TermCriteria::MAX_ITER, 30, 0.001);

                // refining pixel coordinates for given 2d points.
                cornerSubPix(mGray, vPcorner, cv::Size(11, 11), cv::Size(-1, -1), criteria);

                // Displaying the detected corner points on the checker board
                drawChessboardCorners(image, cv::Size(m_vChessBoardSize.y(), m_vChessBoardSize.x()),
                                      vPcorner, bSuccess);

                vvPobj.push_back(vObj);
                vvPimg.push_back(vPcorner);
            }

            imshow("CalibrationImages", image);
            waitKey(30);
        }

        IF_F(vvPobj.empty());

        Mat mR;
        Mat mT;
        calibrateCamera(vvPobj, vvPimg, cv::Size(mGray.rows, mGray.cols), m_mC, m_mD, mR, mT);
        m_mC.at<double>(0, 0) /= static_cast<double>(mGray.cols); // Fx
        m_mC.at<double>(1, 1) /= static_cast<double>(mGray.rows); // Fy
        m_mC.at<double>(0, 2) /= static_cast<double>(mGray.cols); // Cx
        m_mC.at<double>(1, 2) /= static_cast<double>(mGray.rows); // Cy

        std::cout << "Camera Matrix : " << m_mC << std::endl;
        std::cout << "DistCoeffs : " << m_mD << std::endl;
        std::cout << "Rotation vector : " << mR << std::endl;
        std::cout << "Translation vector : " << mT << std::endl;

        return true;
    }

    Mat w_CamCalib::mC(void)
    {
        return m_mC;
    }

    Mat w_CamCalib::mD(void)
    {
        return m_mD;
    }

    void w_CamCalib::update(void)
    {
        IF_(m_path.empty());

        calibRGB(m_path.c_str());
        exit(0);
    }
}
