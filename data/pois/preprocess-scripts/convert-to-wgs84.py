import argparse
from osgeo import gdal

def convert(input_file, output_file):
    # Specify the desired output CRS, e.g., 'EPSG:4326' for WGS84
    output_crs = 'EPSG:4326'
    # Open the input dataset
    dataset = gdal.Open(input_file)
    # Perform the warp operation
    gdal.Warp(output_file, dataset, dstSRS=output_crs)

def main():
    parser = argparse.ArgumentParser(description='Converts the input file to WGS 84')
    parser.add_argument('input', type=str)
    parser.add_argument('output', type=str)
    args = parser.parse_args()
    convert(args.input, args.output)


if __name__ == '__main__':
    main()