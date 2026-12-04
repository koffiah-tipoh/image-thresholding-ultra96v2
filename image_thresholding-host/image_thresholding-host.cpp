#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

#include "xrt/xrt_bo.h"
#include "xrt/xrt_device.h"
#include "xrt/xrt_kernel.h"

using namespace cv;
using Clock = std::chrono::steady_clock;

static double ms_since(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

static void report(const std::string &name, std::vector<double> t, double pixels) {
    std::sort(t.begin(), t.end());
    double mean = std::accumulate(t.begin(), t.end(), 0.0) / t.size();
    double med  = t[t.size() / 2];
    std::cout << name << ": mean " << mean << " ms, median " << med
              << " ms, min " << t.front() << " ms, max " << t.back()
              << " ms, throughput(median) " << pixels / (med * 1e3) << " MP/s\n";
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <xclbin> [image] [iterations]\n";
        return EXIT_FAILURE;
    }
    const std::string xclbin  = argv[1];
    const std::string imgPath = (argc > 2) ? argv[2] : "data/test_image.jpg";
    const int iters           = (argc > 3) ? std::stoi(argv[3]) : 100;

    // ---- Load image ----
    Mat src = imread(imgPath);
    if (src.empty()) { std::cerr << "Could not open " << imgPath << "\n"; return EXIT_FAILURE; }
    Mat grey;
    cvtColor(src, grey, COLOR_BGR2GRAY);
    if (!grey.isContinuous()) grey = grey.clone();

    const unsigned int cols = grey.cols, rows = grey.rows;
    const size_t bytes = (size_t)cols * rows;
    const unsigned int thr = 128, maxVal = 255;
    std::cout << "Image: " << cols << "x" << rows << ", iterations: " << iters << "\n";

    // ---- Software baseline (OpenCV on the ARM CPU) ----
    Mat sw_out;
    threshold(grey, sw_out, thr, maxVal, THRESH_BINARY);          // warm-up
    std::vector<double> t_sw;
    for (int i = 0; i < iters; i++) {
        auto t0 = Clock::now();
        threshold(grey, sw_out, thr, maxVal, THRESH_BINARY);
        t_sw.push_back(ms_since(t0));
    }

    // ---- FPGA setup ----
    xrt::device device(0);
    auto uuid = device.load_xclbin(xclbin);
    xrt::kernel krnl(device, uuid, "image_thresholding_krnl");
    xrt::bo buf_in (device, bytes, krnl.group_id(0));
    xrt::bo buf_out(device, bytes, krnl.group_id(1));
    unsigned char *p_in  = buf_in.map<unsigned char *>();
    unsigned char *p_out = buf_out.map<unsigned char *>();

    memcpy(p_in, grey.data, bytes);
    buf_in.sync(XCL_BO_SYNC_BO_TO_DEVICE);
    krnl(buf_in, buf_out, cols, rows, thr, maxVal).wait();        // warm-up

    // ---- FPGA kernel only (data already on device) ----
    std::vector<double> t_krnl;
    for (int i = 0; i < iters; i++) {
        auto t0 = Clock::now();
        krnl(buf_in, buf_out, cols, rows, thr, maxVal).wait();
        t_krnl.push_back(ms_since(t0));
    }

    // ---- FPGA end to end (copy in, run, copy out) ----
    Mat hw_out(rows, cols, CV_8UC1);
    std::vector<double> t_e2e;
    for (int i = 0; i < iters; i++) {
        auto t0 = Clock::now();
        memcpy(p_in, grey.data, bytes);
        buf_in.sync(XCL_BO_SYNC_BO_TO_DEVICE);
        krnl(buf_in, buf_out, cols, rows, thr, maxVal).wait();
        buf_out.sync(XCL_BO_SYNC_BO_FROM_DEVICE);
        memcpy(hw_out.data, p_out, bytes);
        t_e2e.push_back(ms_since(t0));
    }

    // ---- Correctness ----
    double maxDiff = norm(hw_out, sw_out, NORM_INF);
    std::cout << "\nCorrectness: " << (maxDiff == 0 ? "PASS (identical output)"
                                                   : "FAIL (outputs differ)") << "\n\n";

    // ---- Results ----
    report("Software (OpenCV, ARM CPU)  ", t_sw,   (double)bytes);
    report("FPGA kernel only            ", t_krnl, (double)bytes);
    report("FPGA end to end (with copies)", t_e2e, (double)bytes);

    imwrite("sw_threshold.jpg", sw_out);
    imwrite("hw_threshold.jpg", hw_out);
    return EXIT_SUCCESS;
}

// #include <opencv2/core.hpp>
// #include <opencv2/imgcodecs.hpp>
// #include <opencv2/imgproc.hpp>
// #include <opencv2/highgui.hpp>
// #include <opencv2/videoio.hpp>

// #include <stdlib.h>
// #include <iostream>
// #include <string>
// #include <vector>

// #include "xrt/xrt_bo.h"
// #include "xrt/xrt_device.h"
// #include "xrt/xrt_kernel.h"

// using namespace cv;

// int main(int argc, char *argv[]) {
//     if (argc != 2) {
//         std::cerr << "Usage: " << argv[0] << " <xclbin>" << std::endl;
//         return EXIT_FAILURE;
//     }

//     // Load Image
//     Mat src_image = imread("data/test_image.jpg");
//     if (src_image.empty()) {
//         std::cerr << "Error: Could not open image 'data/test_image.jpg'" << std::endl;
//         return EXIT_FAILURE;
//     }

//     Mat grey_image;
//     cvtColor(src_image, grey_image, COLOR_BGR2GRAY);

//     unsigned int cols = grey_image.cols;
//     unsigned int rows = grey_image.rows;
//     unsigned int DATA_SIZE = cols * rows;
//     size_t size_in_bytes = DATA_SIZE * sizeof(unsigned char);

//     // XRT Setup
//     char *xclbinFilename = argv[1];
//     xrt::device device(0);
//     auto uuid = device.load_xclbin(xclbinFilename);
//     xrt::kernel krnl = xrt::kernel(device, uuid, "image_thresholding_krnl");

//     // Buffers
//     xrt::bo buffer_in = xrt::bo(device, size_in_bytes, krnl.group_id(0));
//     xrt::bo buffer_out = xrt::bo(device, size_in_bytes, krnl.group_id(1));

//     // Copy data
//     unsigned char* ptr_in = buffer_in.map<unsigned char*>();
//     memcpy(ptr_in, grey_image.data, size_in_bytes);
//     buffer_in.sync(XCL_BO_SYNC_BO_TO_DEVICE);

//     // Execution
//     unsigned int threshold_value = 128;
//     unsigned int max_binary_value = 255;
    
//     auto run = krnl(buffer_in, buffer_out, cols, rows, threshold_value, max_binary_value);
//     run.wait();

//     // Retrieve result
//     buffer_out.sync(XCL_BO_SYNC_BO_FROM_DEVICE);
//     unsigned char* ptr_out = buffer_out.map<unsigned char*>();

//     Mat dst(rows, cols, CV_8UC1);
//     memcpy(dst.data, ptr_out, size_in_bytes);

//     // Save result
//     if (imwrite("greythreshold.jpg", dst)) {
//         std::cout << "Successfully saved thresholded image." << std::endl;
//     } else {
//         std::cerr << "Error: Could not save output image." << std::endl;
//     }

//     std::cout << "Bye thresholding image" << std::endl;
//     return EXIT_SUCCESS;
// }