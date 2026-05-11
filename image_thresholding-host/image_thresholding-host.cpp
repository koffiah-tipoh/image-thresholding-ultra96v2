#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/videoio.hpp>

#include <stdlib.h>
#include <iostream>
#include <string>
#include <vector>

#include "xrt/xrt_bo.h"
#include "xrt/xrt_device.h"
#include "xrt/xrt_kernel.h"

using namespace cv;

int main(int argc, char *argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <xclbin>" << std::endl;
        return EXIT_FAILURE;
    }

    // Load Image
    Mat src_image = imread("data/test_image.jpg");
    if (src_image.empty()) {
        std::cerr << "Error: Could not open image 'data/test_image.jpg'" << std::endl;
        return EXIT_FAILURE;
    }

    Mat grey_image;
    cvtColor(src_image, grey_image, COLOR_BGR2GRAY);

    unsigned int cols = grey_image.cols;
    unsigned int rows = grey_image.rows;
    unsigned int DATA_SIZE = cols * rows;
    size_t size_in_bytes = DATA_SIZE * sizeof(unsigned char);

    // XRT Setup
    char *xclbinFilename = argv[1];
    xrt::device device(0);
    auto uuid = device.load_xclbin(xclbinFilename);
    xrt::kernel krnl = xrt::kernel(device, uuid, "image_thresholding_krnl");

    // Buffers
    xrt::bo buffer_in = xrt::bo(device, size_in_bytes, krnl.group_id(0));
    xrt::bo buffer_out = xrt::bo(device, size_in_bytes, krnl.group_id(1));

    // Copy data
    unsigned char* ptr_in = buffer_in.map<unsigned char*>();
    memcpy(ptr_in, grey_image.data, size_in_bytes);
    buffer_in.sync(XCL_BO_SYNC_BO_TO_DEVICE);

    // Execution
    unsigned int threshold_value = 128;
    unsigned int max_binary_value = 255;
    
    auto run = krnl(buffer_in, buffer_out, cols, rows, threshold_value, max_binary_value);
    run.wait();

    // Retrieve result
    buffer_out.sync(XCL_BO_SYNC_BO_FROM_DEVICE);
    unsigned char* ptr_out = buffer_out.map<unsigned char*>();

    Mat dst(rows, cols, CV_8UC1);
    memcpy(dst.data, ptr_out, size_in_bytes);

    // Save result
    if (imwrite("greythreshold.jpg", dst)) {
        std::cout << "Successfully saved thresholded image." << std::endl;
    } else {
        std::cerr << "Error: Could not save output image." << std::endl;
    }

    std::cout << "Bye thresholding image" << std::endl;
    return EXIT_SUCCESS;
}