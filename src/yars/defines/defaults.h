#ifndef __DEFAULTS_H__
#define __DEFAULTS_H__

#define DEFAULT_CAPTURE_DIRECTORY               "video"
#define DEFAULT_FRAMES_DIRECTORY                "frames"
#define DEFAULT_LOG_DIRECTORY                   "log"
#define DEFAULT_CAPTURE_NAME                    "yars.mp4"

#define DEFAULT_SIMULATION_FREQUENCY            100        // in Hz
#define DEFAULT_SOLVER_ITERATIONS               10         // per physics step
#define MINIMAL_SOLVER_ITERATIONS               1
#define MAXIMAL_SOLVER_ITERATIONS               10000
#define DEFAULT_CAPTURE_FRAME_RATE              50         // in Hz
#define DEFAULT_CONTROLLER_FREQUENCY            10         // in Hz

#define DEFAULT_USE_CR                          false
#define DEFAULT_USE_CAPTURE                     false
#define DEFAULT_USE_GUI                         true
#define DEFAULT_USE_OSD                         true
#define DEFAULT_USE_PAUSE                       false
#define DEFAULT_USE_PRINT_TIME_INFORMATION      false
#define DEFAULT_USE_REAL_TIME                   false
#define DEFAULT_USE_RELOAD                      false
#define DEFAULT_USE_SHADOWS                     true
#define DEFAULT_USE_TEXTURES                    true
#define DEFAULT_USE_TRACES                      false
#define DEFAULT_PRINT_TIME                      false
#define DEFAULT_PRINT_CONFIGURATION             false
#define DEFAULT_PRINT_KEYBOARD_SHORTCUTS        false
#define DEFAULT_USE_PSP                         false
#define DEFAULT_USE_PRINT_ROBOT_CONFIGURATION false
#define DEFAULT_CONTROLLER_UPDATE_FREQUENCY     10
#define DEFAULT_FOLLOW_MODE                     0
#define DEFAULT_CONFIG_FILE                     ""
#define DEFAULT_LIB                             "lib"
#define DEFAULT_LIST_COMMAND                    ""
#define DEFAULT_OUT_CONFIG_FILE                 ""
#define DEFAULT_TEXTURES                        ""
#define DEFAULT_DEBUG                           ""
#define DEFAULT_GEOMETRYDEBUG                   ""
//#define DEFAULT_CAPPED_CYLINDER_QUALITY         8
#define DEFAULT_CAPPED_CYLINDER_QUALITY         20
#define DEFAULT_CAPPED_JOINT_AXIS_VISUALISATION_QUALITY 4

#define DEFAULT_USE_REALTIME_MODE              false
#define DEFAULT_USE_AXES_VISUALISATION         false
#define DEFAULT_USE_PRINT_FRAMES_PER_SECOND    false
#define DEFAULT_USE_VISUALISATION              true
#define DEFAULT_USE_CONTROLLER                 true
#define DEFAULT_USE_RESET                      false
#define DEFAULT_USE_PRINT_KEYBOARD_SHORTCUTS   false
#define DEFAULT_USE_SINGLE_STEP                false
#define DEFAULT_EXPORT_GRAPHVIZ                false
#define DEFAULT_USE_FOLLOW_MODE                false
#define DEFAULT_EXIT                           false
#define DEFAULT_SYNC_GUI                       false
#define DEFAULT_LIBRARIES                      ""
#define DEFAULT_REALTIME_FACTOR                1.0
#define DEFAULT_VIDEO_CODEC                    "x264"
#define DEFAULT_BE_SILENT                      false
#define DEFAULT_RANDOM_SEED                    0
#define DEFAULT_USE_RANDOM_SEED                false

#define DEFAULT_XML                            "" // stdin is -

#endif // __DEFAULTS_H__
