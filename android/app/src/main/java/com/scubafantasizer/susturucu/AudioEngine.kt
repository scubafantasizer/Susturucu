package com.scubafantasizer.susturucu

/**
 * JNI wrapper for the native OboeEngine.
 * All audio processing happens in C++; this class is a thin bridge.
 */
class AudioEngine {

    external fun nativeStart(): Boolean
    external fun nativeStop()
    external fun nativeSetEnabled(enabled: Boolean)
    external fun nativeIsEnabled(): Boolean
    external fun nativeStartCalibration(): Boolean
    external fun nativeCalibrationState(): Int       // 0=Idle 1=Playing 2=Correlating 3=Done 4=Failed
    external fun nativeCalibrationDelaySamples(): Int

    companion object {
        init {
            System.loadLibrary("susturucu")
        }

        const val STATE_IDLE         = 0
        const val STATE_PLAYING      = 1
        const val STATE_CORRELATING  = 2
        const val STATE_DONE         = 3
        const val STATE_FAILED       = 4
    }
}
