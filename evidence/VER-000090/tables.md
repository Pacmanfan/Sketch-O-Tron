# VER-000090 tables (generated from results.tsv / the results directory; PROTOTYPE ESTIMATES unless marked C++)

## All configuration tables (tables.py)

### T1 resolution
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 2.0 (the PC) | 94.55 | 89.1 | 0.988 | 0.984 | 0.875 | 0.894 | 7.6 | 15.3 |
| 1.5 | 93.76 | 87.5 | 0.981 | 0.985 | 0.853 | 0.886 | 8.6 | 16.0 |
| 1.0 | 93.66 | 88.9 | 0.982 | 0.974 | 0.868 | 0.881 | 6.6 | 15.6 |
| 0.75 | 92.76 | 87.5 | 0.980 | 0.957 | 0.855 | 0.879 | 7.1 | 15.5 |
| 0.5 | 91.11 | 83.5 | 0.981 | 0.935 | 0.826 | 0.860 | 10.8 | 15.2 |
| 0.31 (160 px) | 88.61 | 77.2 | 0.971 | 0.905 | 0.814 | 0.812 | 42.4 | 14.8 |

### T2 rules
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| median of the searched values, method known (oracle) | 92.44 | 85.2 | 0.979 | 0.971 | 0.832 | 0.865 | 4.9 | 14.4 |
| vectorize.py start values, method known (oracle) | 92.49 | 87.8 | 0.979 | 0.976 | 0.820 | 0.873 | 7.7 | 14.9 |
| ink for every picture (median values) | 92.17 | 85.2 | 0.979 | 0.964 | 0.832 | 0.862 | 3.1 | 14.1 |
| ink for every picture (start values) | 92.17 | 85.2 | 0.979 | 0.964 | 0.832 | 0.862 | 3.1 | 14.1 |
| tone for every picture (median values) | 92.94 | 85.2 | 0.977 | 0.988 | 0.826 | 0.874 | 16.1 | 14.1 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ink, threshold by Otsu | 92.16 | 88.2 | 0.982 | 0.978 | 0.801 | 0.868 | 8.9 | 15.0 |
| auto method + Otsu threshold + run-length thickness | 90.65 | 86.7 | 0.980 | 0.967 | 0.778 | 0.835 | 8.8 | 13.6 |

### T2b rules 0.75
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| median, method known (oracle) | 92.03 | 85.3 | 0.980 | 0.956 | 0.827 | 0.873 | 5.6 | 15.0 |
| ink for every picture | 91.16 | 67.4 | 0.977 | 0.933 | 0.837 | 0.863 | 2.8 | 14.6 |
| tone for every picture | 92.52 | 85.3 | 0.975 | 0.987 | 0.816 | 0.868 | 19.1 | 14.2 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ink, Otsu threshold | 92.02 | 86.9 | 0.982 | 0.963 | 0.810 | 0.875 | 5.1 | 15.4 |
| auto method + Otsu + thickness | 89.11 | 83.4 | 0.979 | 0.936 | 0.772 | 0.813 | 5.0 | 11.9 |

### T3 subst 1.0
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| PC (vectorize.py, OpenCV) | 93.66 | 88.9 | 0.982 | 0.974 | 0.868 | 0.881 | 6.6 | 15.6 |
| banded integer Gaussian, 8-bit | 93.44 | 87.4 | 0.979 | 0.974 | 0.866 | 0.877 | 6.8 | 15.6 |
| banded integer Gaussian, 16-bit | 93.47 | 87.9 | 0.979 | 0.974 | 0.866 | 0.878 | 6.4 | 15.6 |
| disk opening on bitsets (row spans) | 93.66 | 88.9 | 0.982 | 0.974 | 0.868 | 0.881 | 6.6 | 15.6 |
| square opening (cheaper) | 93.22 | 87.9 | 0.981 | 0.972 | 0.862 | 0.871 | 6.6 | 14.8 |
| speck removal by bounded fills, no labels | 93.66 | 88.9 | 0.982 | 0.974 | 0.868 | 0.881 | 6.6 | 15.6 |
| read-only tracer on the 1-bit skeleton | 93.66 | 88.9 | 0.982 | 0.974 | 0.868 | 0.881 | 6.6 | 15.6 |
| contours by boundary pixels + thinning + the tracer | 93.49 | 88.9 | 0.980 | 0.974 | 0.866 | 0.878 | 6.6 | 15.7 |
| streaming row hatching, runs + joins | 93.58 | 88.9 | 0.982 | 0.974 | 0.867 | 0.879 | 6.5 | 15.6 |
| streaming row hatching, runs only | 93.51 | 88.9 | 0.980 | 0.974 | 0.867 | 0.877 | 6.4 | 15.6 |
| all device substitutes together | 93.55 | 87.8 | 0.981 | 0.974 | 0.867 | 0.878 | 6.3 | 15.7 |

### T3b subst 0.75
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| PC | 92.76 | 87.5 | 0.980 | 0.957 | 0.855 | 0.879 | 7.1 | 15.5 |
| blur q8 | 92.75 | 86.7 | 0.980 | 0.957 | 0.855 | 0.879 | 7.0 | 15.5 |
| blur q16 | 92.73 | 87.7 | 0.980 | 0.957 | 0.854 | 0.879 | 7.0 | 15.5 |
| open bitset | 92.76 | 87.5 | 0.980 | 0.957 | 0.855 | 0.879 | 7.1 | 15.5 |
| open square | 92.17 | 85.8 | 0.979 | 0.952 | 0.845 | 0.870 | 7.2 | 14.5 |
| speck fill | 92.76 | 87.5 | 0.980 | 0.957 | 0.855 | 0.879 | 7.1 | 15.5 |
| trace bitset | 92.76 | 87.5 | 0.980 | 0.957 | 0.855 | 0.879 | 7.1 | 15.5 |
| contour boundary | 92.76 | 87.5 | 0.981 | 0.957 | 0.854 | 0.879 | 7.2 | 15.5 |
| hatch stream | 92.81 | 87.5 | 0.981 | 0.957 | 0.856 | 0.880 | 7.0 | 15.8 |
| hatch runs | 92.94 | 87.7 | 0.983 | 0.957 | 0.857 | 0.882 | 7.3 | 15.6 |
| all device substitutes | 92.67 | 87.4 | 0.979 | 0.957 | 0.853 | 0.879 | 7.2 | 15.8 |

### T4 input
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| stored 160 px copy, bilinear, K=1 | 91.29 | 81.7 | 0.980 | 0.921 | 0.843 | 0.876 | 4.2 | 12.3 |
| stored copy, nearest, K=1 | 90.79 | 78.4 | 0.978 | 0.922 | 0.835 | 0.862 | 5.3 | 12.6 |
| JPEG upload 320 px, K=1 | 93.02 | 87.7 | 0.981 | 0.957 | 0.863 | 0.882 | 5.2 | 13.9 |
| JPEG upload 480 px, K=1 | 93.26 | 88.2 | 0.978 | 0.971 | 0.864 | 0.876 | 6.3 | 14.9 |
| JPEG upload 640 px, K=1 | 93.24 | 87.8 | 0.977 | 0.973 | 0.864 | 0.874 | 6.5 | 15.3 |
| stored copy, bilinear, K=0.75 | 90.76 | 80.5 | 0.979 | 0.911 | 0.837 | 0.874 | 4.8 | 12.5 |
| stored copy, nearest, K=0.75 | 90.39 | 79.6 | 0.977 | 0.918 | 0.827 | 0.857 | 5.9 | 12.6 |
| JPEG 320 px, K=0.75 | 92.40 | 87.0 | 0.982 | 0.946 | 0.852 | 0.880 | 5.7 | 14.2 |
| JPEG 480 px, K=0.75 | 92.95 | 88.0 | 0.985 | 0.955 | 0.857 | 0.883 | 6.8 | 15.1 |
| JPEG 640 px, K=0.75 | 92.85 | 87.3 | 0.982 | 0.957 | 0.856 | 0.880 | 6.8 | 15.4 |
| stored copy at 160 px (K=0.31) | 88.16 | 76.0 | 0.966 | 0.898 | 0.813 | 0.810 | 40.4 | 13.9 |

### T4b input fixed
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| original, tone defaults | 92.79 | 86.4 | 0.979 | 0.989 | 0.817 | 0.872 | 20.1 | 14.1 |
| JPEG 480 px, tone defaults | 92.77 | 86.8 | 0.979 | 0.989 | 0.816 | 0.870 | 19.5 | 14.0 |
| stored 160 px copy, tone defaults | 92.86 | 85.4 | 0.978 | 0.980 | 0.836 | 0.870 | 18.1 | 12.9 |
| stored copy, searched values | 91.40 | 82.2 | 0.980 | 0.925 | 0.845 | 0.874 | 7.7 | 12.6 |
| stored copy, ink (Otsu) | 89.97 | 60.1 | 0.976 | 0.924 | 0.802 | 0.858 | 7.4 | 11.7 |

### T5 tone_k
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1.25 | 92.98 | 85.5 | 0.981 | 0.982 | 0.832 | 0.874 | 17.2 | 13.0 |
| 1.0 | 92.86 | 85.4 | 0.978 | 0.980 | 0.836 | 0.870 | 18.1 | 12.9 |
| 0.75 | 92.69 | 86.5 | 0.980 | 0.977 | 0.831 | 0.869 | 21.6 | 12.9 |
| 0.625 | 92.49 | 83.7 | 0.977 | 0.973 | 0.833 | 0.867 | 22.9 | 13.1 |
| 0.5 | 92.28 | 81.2 | 0.977 | 0.968 | 0.836 | 0.861 | 25.6 | 14.3 |
| 0.31 | 90.15 | 80.5 | 0.967 | 0.948 | 0.824 | 0.814 | 57.3 | 16.0 |

### T6 tonedef
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| A: median (sigma 1.2, edge 0.5, levels 0.35/0.6, spacing 3.4) | 92.86 | 85.4 | 0.978 | 0.980 | 0.836 | 0.870 | 18.1 | 12.9 |
| B: vectorize.py start (sigma 0.8, spacing 2.5) | 92.23 | 86.4 | 0.979 | 0.987 | 0.776 | 0.886 | 20.3 | 16.7 |
| C: spacing 2.5 | 92.46 | 86.3 | 0.980 | 0.982 | 0.790 | 0.890 | 18.8 | 15.9 |
| D: three levels 0.25/0.45/0.65 | 92.67 | 86.6 | 0.981 | 0.985 | 0.793 | 0.891 | 24.6 | 16.8 |
| E: three levels, spacing 2.6 | 91.31 | 86.6 | 0.981 | 0.987 | 0.721 | 0.892 | 27.4 | 20.5 |
| F: sigma 0.8 | 92.70 | 85.3 | 0.978 | 0.985 | 0.824 | 0.867 | 20.2 | 13.5 |
| G: levels 0.3/0.55/0.8 | 89.23 | 85.1 | 0.970 | 0.997 | 0.656 | 0.855 | 90.2 | 19.4 |
| H: sigma 1.8 | 92.86 | 83.6 | 0.979 | 0.968 | 0.847 | 0.876 | 15.2 | 12.2 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| tone islands under (2 spacings)^2 removed (A) | 92.85 | 85.1 | 0.980 | 0.973 | 0.846 | 0.868 | 21.4 | 12.5 |
| under (3 spacings)^2 | 92.79 | 85.1 | 0.980 | 0.972 | 0.847 | 0.865 | 21.1 | 12.3 |
| under (4 spacings)^2 | 92.72 | 85.1 | 0.980 | 0.972 | 0.847 | 0.863 | 20.7 | 12.2 |
| under (6 spacings)^2 | 92.63 | 85.1 | 0.980 | 0.971 | 0.847 | 0.858 | 20.6 | 11.9 |

### T7 srcblur
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=1, blurs at the working size | 92.86 | 85.4 | 0.978 | 0.980 | 0.836 | 0.870 | 18.1 | 12.9 |
| K=1, blurs on the 160 px copy, 16-bit | 93.04 | 86.5 | 0.980 | 0.984 | 0.832 | 0.875 | 20.1 | 13.4 |
| K=1, blurs on the 160 px copy, 8-bit | 93.00 | 85.5 | 0.979 | 0.984 | 0.832 | 0.873 | 21.2 | 13.5 |
| K=0.75, at the working size | 92.69 | 86.5 | 0.980 | 0.977 | 0.831 | 0.869 | 21.6 | 12.9 |
| K=0.75, on the 160 px copy, 8-bit | 92.61 | 85.9 | 0.978 | 0.981 | 0.824 | 0.868 | 23.9 | 13.5 |
| K=0.5, at the working size | 92.28 | 81.2 | 0.977 | 0.968 | 0.836 | 0.861 | 25.6 | 14.3 |
| K=0.5, on the 160 px copy, 8-bit | 92.26 | 82.7 | 0.975 | 0.971 | 0.834 | 0.861 | 27.3 | 14.7 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=1 stored copy | 93.00 | 85.5 | 0.979 | 0.984 | 0.832 | 0.873 | 21.2 | 13.5 |
| K=1 framed 160 px canvas | 92.85 | 85.1 | 0.980 | 0.973 | 0.846 | 0.868 | 21.4 | 12.5 |
| K=0.75 stored copy | 92.61 | 85.9 | 0.978 | 0.981 | 0.824 | 0.868 | 23.9 | 13.5 |
| K=0.75 framed 160 px canvas | 92.48 | 83.4 | 0.978 | 0.970 | 0.840 | 0.863 | 24.5 | 12.4 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=1 framed 112 px canvas (low-memory width) | 91.56 | 75.3 | 0.975 | 0.945 | 0.845 | 0.856 | 21.7 | 11.3 |
| K=0.75 framed 112 px canvas | 91.38 | 74.3 | 0.975 | 0.941 | 0.844 | 0.856 | 25.3 | 11.3 |

### T8 routes on PC strokes
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| whole-picture postman (vectorize.py) | 93.66 | 88.9 | 0.982 | 0.974 | 0.868 | 0.881 | 6.6 | 15.6 |
| postman, joins not cut at ink | 93.70 | 87.9 | 0.983 | 0.975 | 0.869 | 0.881 | 6.7 | 15.3 |
| bounded greedy Euler | 93.17 | 86.7 | 0.975 | 0.977 | 0.860 | 0.871 | 14.1 | 15.2 |
| bounded greedy, joins cut at ink | 93.22 | 87.3 | 0.976 | 0.977 | 0.859 | 0.872 | 13.5 | 15.6 |
| today's device planner (greedy batches, A* through ink) | 92.01 | 85.2 | 0.968 | 0.982 | 0.824 | 0.852 | 35.2 | 15.5 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| postman, 4 candidates per odd node | 93.65 | 88.9 | 0.982 | 0.975 | 0.868 | 0.881 | 7.1 | 15.3 |
| postman, 2 candidates | 93.68 | 88.9 | 0.983 | 0.975 | 0.868 | 0.880 | 7.1 | 15.5 |
| tiles of 4096 ends | 93.73 | 87.9 | 0.983 | 0.975 | 0.869 | 0.881 | 7.2 | 15.4 |
| tiles of 2048 ends | 93.80 | 88.3 | 0.984 | 0.975 | 0.869 | 0.882 | 8.6 | 15.6 |
| tiles of 1024 ends | 93.77 | 88.0 | 0.984 | 0.976 | 0.868 | 0.881 | 9.9 | 15.7 |
| 1024 ends, 4 candidates | 93.75 | 88.2 | 0.984 | 0.976 | 0.868 | 0.881 | 10.5 | 15.7 |
| 512 ends | 93.76 | 87.8 | 0.984 | 0.976 | 0.867 | 0.881 | 11.7 | 15.8 |
| 512 ends, 4 candidates | 93.61 | 87.6 | 0.982 | 0.977 | 0.865 | 0.878 | 12.4 | 15.9 |
| 512 ends, 2 candidates | 93.70 | 87.5 | 0.983 | 0.977 | 0.867 | 0.879 | 12.3 | 16.0 |
| 256 ends | 93.58 | 87.4 | 0.982 | 0.977 | 0.863 | 0.877 | 13.9 | 16.0 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ink map at full resolution | 93.75 | 88.2 | 0.984 | 0.976 | 0.868 | 0.881 | 10.5 | 15.7 |
| ink map, 2-unit cells | 93.65 | 87.8 | 0.983 | 0.976 | 0.867 | 0.879 | 11.7 | 15.5 |
| 4-unit cells | 93.57 | 87.9 | 0.982 | 0.976 | 0.864 | 0.877 | 13.4 | 15.3 |
| 8-unit cells | 93.36 | 86.8 | 0.978 | 0.977 | 0.863 | 0.873 | 15.4 | 15.2 |

### T8b routes 0.75 PC
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| postman | 92.76 | 87.5 | 0.980 | 0.957 | 0.855 | 0.879 | 7.1 | 15.5 |
| postman, joins not cut | 93.00 | 87.8 | 0.984 | 0.958 | 0.857 | 0.882 | 7.4 | 15.2 |
| bounded greedy | 92.49 | 86.6 | 0.974 | 0.962 | 0.852 | 0.870 | 14.2 | 15.2 |
| device planner | 91.68 | 85.2 | 0.967 | 0.970 | 0.828 | 0.852 | 35.0 | 15.1 |

### T9 routes on design
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=1 whole-picture postman | 92.60 | 82.7 | 0.974 | 0.972 | 0.846 | 0.866 | 17.6 | 12.1 |
| K=1 tiles 2048 | 92.90 | 85.1 | 0.979 | 0.973 | 0.849 | 0.869 | 19.2 | 12.3 |
| K=1 tiles 1536 | 92.92 | 85.1 | 0.980 | 0.973 | 0.848 | 0.870 | 19.9 | 12.4 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=1 tiles 1024 | 92.85 | 85.1 | 0.980 | 0.973 | 0.846 | 0.868 | 21.4 | 12.5 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=1 tiles 384 | 92.47 | 84.8 | 0.976 | 0.973 | 0.839 | 0.860 | 24.2 | 13.0 |
| K=1 tiles 256 | 92.42 | 84.0 | 0.977 | 0.974 | 0.838 | 0.858 | 25.9 | 13.3 |
| K=1 device planner | 89.86 | 84.7 | 0.958 | 0.980 | 0.771 | 0.816 | 56.5 | 12.9 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=0.75 whole-picture postman | 92.56 | 84.0 | 0.977 | 0.969 | 0.845 | 0.866 | 21.3 | 12.1 |
| K=0.75 tiles 1024 | 92.48 | 83.4 | 0.978 | 0.970 | 0.840 | 0.863 | 24.5 | 12.4 |
| K=0.75 tiles 384 | 92.19 | 83.4 | 0.976 | 0.970 | 0.834 | 0.857 | 28.1 | 13.0 |
| K=0.75 tiles 384, 4-unit ink map | 92.18 | 85.4 | 0.976 | 0.970 | 0.833 | 0.857 | 29.1 | 12.9 |
| K=0.75 tiles 256 | 92.01 | 81.6 | 0.974 | 0.971 | 0.830 | 0.853 | 30.1 | 13.2 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| K=1 bounded greedy (stored copy) | 92.17 | 86.2 | 0.970 | 0.986 | 0.815 | 0.862 | 25.7 | 12.5 |
| K=1 device planner (stored copy) | 89.50 | 85.5 | 0.956 | 0.990 | 0.739 | 0.818 | 60.4 | 14.0 |

### T10 tiers
| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Tier 1: K=1, tiles 1024, 2-unit ink map | 92.85 | 85.1 | 0.980 | 0.973 | 0.846 | 0.868 | 21.4 | 12.5 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Tier 2: K=1, tiles 384, 2-unit ink map | 92.47 | 84.8 | 0.976 | 0.973 | 0.839 | 0.860 | 24.2 | 13.0 |

| Configuration | Accuracy (mean) | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm (mean) | Minutes (mean) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Tier 3: K=0.75, tiles 384, 4-unit ink map | 92.18 | 85.4 | 0.976 | 0.970 | 0.833 | 0.857 | 29.1 | 12.9 |
| Tier 4: K=0.5, tiles 256, 4-unit ink map | 91.68 | 80.1 | 0.974 | 0.961 | 0.834 | 0.848 | 33.7 | 13.6 |


## Memory model (memory_model.py; Estimate)

| Stage | Tier 1 (K = 1, 519 x 348 px) | Tier 2 (K = 1, 519 x 348 px) | Tier 3 (K = 0.75, 390 x 261 px) | Tier 4 (K = 0.5, 260 x 174 px) | Tier 5 (K = 0.308, 160 x 108 px) |
|---|---:|---:|---:|---:|---:|
| Edge bitset (one bit per working pixel) | 22.1 KB | 22.1 KB | 12.5 KB | 5.6 KB | 2.1 KB |
| A. XDoG lines into the bitset | 27.5 KB | 27.5 KB | 17.6 KB | 10.5 KB | 6.8 KB |
| B. Thinning in place + tracing into the stroke IR | 28.1 KB | 28.1 KB | 17.2 KB | 9.0 KB | 3.9 KB |
| C. Tone hatching, streamed (per level) | 9.2 KB | 9.2 KB | 7.5 KB | 6.5 KB | 6.2 KB |
| D. Tiled postman route, candidates kept in a sorted list | 53.9 KB | 22.8 KB | 17.5 KB | 12.6 KB | 5.2 KB |
| D. Tiled postman route, candidates made when needed (chosen) | 39.8 KB | 21.2 KB | 16.0 KB | 11.6 KB | 4.9 KB |
| of which the ink map | 5.5 KB | 5.5 KB | 1.4 KB | 1.4 KB | 0.3 KB |
| **Peak (the largest stage, chosen router)** | **39.8 KB** | **28.1 KB** | **17.6 KB** | **11.6 KB** | **6.8 KB** |
| Peak + 10 % (allocator, rounding) | 44 KB | 31 KB | 19 KB | 13 KB | 7 KB |

Counts used (maxima over the 24 pictures): Tier 1: tile nodes 630, odd 332, edges 912, candidates 2318, longest chain 1134 px; Tier 2: tile nodes 255, odd 144, edges 404, candidates 432, longest chain 1134 px; Tier 3: tile nodes 241, odd 128, edges 367, candidates 384, longest chain 818 px; Tier 4: tile nodes 157, odd 84, edges 236, candidates 252, longest chain 507 px; Tier 5: tile nodes 46, odd 28, edges 74, candidates 84, longest chain 114 px

## Accuracy per tier with bootstrap intervals

| Tier | Settings | Work memory needed | Accuracy, mean (95 % CI) | Lowest | Against the PC drawings (95 % CI) | Against today's best raster look (95 % CI); better on | Lowest precision / recall | Paper crossed, cm: mean / max | Minutes: mean / max |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Tier 1 | K = 1, tiles of 1024 ends, 2-unit ink map | 44 KB | 92.85 (91.7–93.9) | 85.1 | -1.70 (-2.8 to -0.8) | +18.6 (+15.9 to +21.1); 24 of 24 | 0.937 / 0.837 | 21.4 / 74.8 | 12.5 / 32.7 |
| Tier 2 | K = 1, tiles of 384 ends, 2-unit ink map | 31 KB | 92.47 (91.3–93.5) | 84.8 | -2.09 (-3.2 to -1.1) | +18.2 (+15.6 to +20.7); 24 of 24 | 0.914 / 0.835 | 24.2 / 72.1 | 13.0 / 33.4 |
| Tier 3 | K = 0.75, tiles of 384 ends, 4-unit ink map | 19 KB | 92.18 (91.1–93.1) | 85.4 | -2.37 (-3.4 to -1.4) | +17.9 (+15.4 to +20.3); 24 of 24 | 0.909 / 0.813 | 29.1 / 78.9 | 12.9 / 33.3 |
| Tier 4 | K = 0.5, tiles of 256 ends, 4-unit ink map | 13 KB | 91.68 (90.2–92.9) | 80.1 | -2.87 (-3.9 to -1.9) | +17.4 (+15.0 to +19.8); 24 of 24 | 0.893 / 0.772 | 33.7 / 77.6 | 13.6 / 35.1 |
| Tier 5 | K = 0.31 (160 px), tiles of 64 ends, 8-unit ink map | 7 KB | 89.11 (87.8–90.2) | 79.8 | -5.44 (-6.4 to -4.5) | +14.8 (+12.8 to +16.8); 24 of 24 | 0.858 / 0.789 | 73.5 / 171.8 | 17.0 / 44.1 |

Reference: PC drawings 94.55; today's best raster look per picture 74.30.

## Per picture

| Picture | PC drawing | Today's best raster look | Tier 1 | Tier 1 precision / recall | Tier 1 paper, cm | Tier 1 minutes | Tier 3 | Tier 1 strokes ordered by today's planner |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| ancient-tree | 92.0 | 67.1 (outline_shade) | 91.1 | 0.979 / 0.937 | 39.2 | 10.1 | 90.3 | 87.4 |
| bird-tessellation | 97.2 | 77.0 (photo) | 94.5 | 0.989 / 0.989 | 22.6 | 19.8 | 93.7 | 89.9 |
| butterfly | 97.0 | 73.7 (outline_shade) | 95.6 | 0.988 / 0.989 | 20.0 | 11.5 | 94.7 | 89.4 |
| cat | 95.1 | 75.7 (crosshatch) | 94.6 | 0.985 / 0.977 | 18.7 | 9.7 | 94.0 | 90.6 |
| celtic-knot | 95.9 | 81.1 (photo) | 95.5 | 0.994 / 0.985 | 16.1 | 24.5 | 94.6 | 89.9 |
| city-skyline | 93.2 | 67.5 (crosshatch) | 90.7 | 0.964 / 0.915 | 27.5 | 5.8 | 90.7 | 90.3 |
| eagle | 97.2 | 69.8 (outline_shade) | 95.0 | 0.988 / 0.962 | 19.9 | 12.0 | 93.8 | 88.8 |
| elephant | 97.3 | 80.9 (crosshatch) | 94.5 | 0.995 / 0.993 | 10.9 | 13.2 | 93.8 | 92.9 |
| fern | 89.1 | 63.9 (sketch) | 86.5 | 0.945 / 0.837 | 27.5 | 1.8 | 85.4 | 84.7 |
| flower-of-life | 95.9 | 62.4 (photo) | 95.3 | 0.979 / 1.000 | 22.0 | 11.6 | 94.4 | 86.6 |
| full-moon | 94.5 | 80.0 (crosshatch) | 89.6 | 0.999 / 0.998 | 8.1 | 23.5 | 89.1 | 89.1 |
| gothic-cathedral | 94.3 | 81.9 (crosshatch) | 94.1 | 0.986 / 0.996 | 2.9 | 11.8 | 94.4 | 93.3 |
| impossible-triangle | 95.8 | 72.8 (crosshatch) | 93.2 | 0.957 / 0.999 | 0.2 | 2.4 | 90.5 | 91.8 |
| lone-tree | 93.6 | 75.4 (photo) | 92.5 | 0.981 / 0.979 | 49.6 | 17.6 | 91.8 | 89.8 |
| owl | 90.8 | 83.4 (photo) | 92.5 | 0.999 / 0.993 | 19.3 | 32.7 | 92.3 | 90.4 |
| pagoda | 97.2 | 74.5 (crosshatch) | 94.8 | 0.989 / 0.997 | 19.9 | 16.7 | 94.5 | 90.3 |
| pinecone | 92.9 | 76.1 (crosshatch) | 94.8 | 0.987 / 0.978 | 4.7 | 8.1 | 94.5 | 92.7 |
| pocket-watch | 92.5 | 71.3 (crosshatch) | 93.4 | 0.988 / 0.987 | 5.2 | 10.4 | 92.6 | 91.0 |
| profile | 96.1 | 82.0 (crosshatch) | 85.1 | 0.989 / 1.000 | 0.3 | 7.5 | 85.4 | 85.4 |
| roses | 95.9 | 77.4 (crosshatch) | 95.1 | 0.989 / 0.987 | 5.8 | 7.9 | 94.1 | 93.2 |
| saturn | 95.4 | 76.4 (crosshatch) | 91.9 | 0.966 / 0.965 | 74.8 | 9.5 | 91.5 | 90.2 |
| seashell | 94.3 | 74.3 (crosshatch) | 94.6 | 0.987 / 0.959 | 14.6 | 8.5 | 93.6 | 91.7 |
| spaceship | 93.1 | 61.6 (outline_shade) | 91.5 | 0.937 / 0.940 | 23.4 | 5.1 | 90.5 | 88.8 |
| stone-bridge | 92.9 | 77.1 (crosshatch) | 92.2 | 0.963 / 0.986 | 61.2 | 18.9 | 91.8 | 88.4 |

## Paired comparisons and design statistics

```
device design, Wi-Fi off (K=1, cap 1024)
  mean 92.85  sd 2.76  se 0.56  95% bootstrap CI 91.69..93.87  min 85.1 (profile)
  vs PC SVG: mean diff -1.70 CI -2.79..-0.81; better on 4 of 24
  vs device raster best: mean diff +18.56 CI +15.95..+21.12; better on 24 of 24; worst margin +3.1
  precision min 0.937  recall min 0.837  minutes mean 12.5 max 32.7  paper mean 21.4 cm max 74.8
device design, Wi-Fi on (K=0.75, cap 512)
  mean 92.26  sd 2.99  se 0.61  95% bootstrap CI 91.00..93.34  min 83.4 (fern)
  vs PC SVG: mean diff -2.29 CI -3.38..-1.32; better on 4 of 24
  vs device raster best: mean diff +17.97 CI +15.49..+20.51; better on 24 of 24; worst margin +3.5
  precision min 0.909  recall min 0.813  minutes mean 12.9 max 33.3  paper mean 27.2 cm max 80.9

picture               PC SVG  raster (look)            off     on paper off cm min off
ancient-tree            92.0    67.1 outline_shade    91.1   90.5         39.2    10.1
bird-tessellation       97.2    77.0 photo            94.5   94.2         22.6    19.8
butterfly               97.0    73.7 outline_shade    95.6   94.8         20.0    11.5
cat                     95.1    75.7 crosshatch       94.6   94.5         18.7     9.7
celtic-knot             95.9    81.1 photo            95.5   94.9         16.1    24.5
city-skyline            93.2    67.5 crosshatch       90.7   90.4         27.5     5.8
eagle                   97.2    69.8 outline_shade    95.0   93.8         19.9    12.0
elephant                97.3    80.9 crosshatch       94.5   94.4         10.9    13.2
fern                    89.1    63.9 sketch           86.5   83.4         27.5     1.8
flower-of-life          95.9    62.4 photo            95.3   94.8         22.0    11.6
full-moon               94.5    80.0 crosshatch       89.6   89.1          8.1    23.5
gothic-cathedral        94.3    81.9 crosshatch       94.1   94.5          2.9    11.8
impossible-triangle     95.8    72.8 crosshatch       93.2   90.5          0.2     2.4
lone-tree               93.6    75.4 photo            92.5   92.0         49.6    17.6
owl                     90.8    83.4 photo            92.5   92.3         19.3    32.7
pagoda                  97.2    74.5 crosshatch       94.8   94.6         19.9    16.7
pinecone                92.9    76.1 crosshatch       94.8   94.6          4.7     8.1
pocket-watch            92.5    71.3 crosshatch       93.4   92.8          5.2    10.4
profile                 96.1    82.0 crosshatch       85.1   85.4          0.3     7.5
roses                   95.9    77.4 crosshatch       95.1   94.2          5.8     7.9
saturn                  95.4    76.4 crosshatch       91.9   91.5         74.8     9.5
seashell                94.3    74.3 crosshatch       94.6   93.9         14.6     8.5
spaceship               93.1    61.6 outline_shade    91.5   91.5         23.4     5.1
stone-bridge            92.9    77.1 crosshatch       92.2   91.7         61.2    18.9
MEAN                   94.55   74.30                 92.85  92.26
design K=1 vs K=0.75 (frame, tiled1024p4)                              diff +0.37  95% CI +0.15..+0.67  (+ on 19/24)
design Wi-Fi off (K1 t1024) vs Wi-Fi on (K0.75 t384 grid4)             diff +0.68  95% CI +0.45..+0.93  (+ on 21/24)
design K=1: tiled1024 route vs device planner                          diff +2.99  95% CI +2.18..+3.87  (+ on 23/24)
design K=1: tiled1024 vs whole-picture postman                         diff +0.25  95% CI -0.11..+0.68  (+ on 10/24)
tone K=1: stored 160 px copy vs 480 px JPEG (tiled1024p4)              diff +0.09  95% CI -0.20..+0.37  (+ on 13/24)
tone K=1: framed 160 canvas vs stored copy (tiled1024p4)               diff -0.14  95% CI -0.39..+0.07  (+ on 9/24)
searched params K=1: stored copy vs 480 px JPEG                        diff -1.97  95% CI -2.96..-1.15  (+ on 3/24)
orig K=1: tone-all fixed vs ink-all fixed                              diff +0.77  95% CI -0.09..+1.67  (+ on 17/24)
orig K=1: searched vs tone-all fixed                                   diff +0.72  95% CI -0.28..+1.95  (+ on 13/24)
chosen params K=1: all device substitutes vs PC                        diff -0.11  95% CI -0.35..+0.14  (+ on 9/24)
```
