extern "C" {
    void image_thresholding_krnl(
            unsigned char *input_image,
            unsigned char *output_image,
            unsigned int n,
            unsigned int m,
            unsigned int threshold,
            unsigned int maxVal) {
        #pragma HLS INTERFACE m_axi     port=input_image  offset=slave bundle=gmem0 depth=1024
        #pragma HLS INTERFACE m_axi     port=output_image offset=slave bundle=gmem1 depth=1024
        #pragma HLS INTERFACE s_axilite port=input_image bundle=control
        #pragma HLS INTERFACE s_axilite port=output_image bundle=control
        #pragma HLS INTERFACE s_axilite port=n bundle=control
        #pragma HLS INTERFACE s_axilite port=m bundle=control
        #pragma HLS INTERFACE s_axilite port=threshold bundle=control
        #pragma HLS INTERFACE s_axilite port=maxVal bundle=control
        #pragma HLS INTERFACE s_axilite port=return bundle=control

        const unsigned int size = n * m;

        threshold_loop:
            for (unsigned int i = 0; i < size; i++) {
                #pragma HLS PIPELINE II=1
                output_image[i] = (input_image[i] > threshold) ? maxVal : 0;
            }
    }
}