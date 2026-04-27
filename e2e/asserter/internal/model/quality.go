package model

// Quality and Status values mirror xboard's pkg/boarddef/spot_value.h
// enums. The asserter treats the xboard wire bytes as the source of truth
// — if the enum changes, update these mirrors and the engine tests will
// pin the new semantics.

// XbrotherValueQuality mirrors pkg/boarddef/spot_value.h.
const (
	QualityGood         = 0
	QualityInvalid      = 1 // "Invaild" in xboard source — typo preserved.
	QualityOldData      = 2
	QualityOutOfRange   = 3
	QualityInconsist    = 4
	QualityOverflow     = 5
	QualityBadReference = 6
	QualityOscillatory  = 7
	QualitySource       = 8
)

// XbrotherStatus mirrors pkg/boarddef/spot_value.h.
const (
	StatusCommunicationError = 0
	StatusNormal             = 1
	StatusHigher             = 2
	StatusAbnormalValue      = 3
	StatusLower              = 4
	StatusErrorData          = 5
	StatusConfirm            = 6
	StatusEvent              = 7
	StatusStopCollect        = 30
	StatusUnknown            = 255 // 0xff
)

// IsFaultQuality reports whether q represents a non-Good quality that
// signals the value may be stale / wrong. Used by L3 contract checks.
func IsFaultQuality(q int) bool {
	return q != QualityGood
}

// IsNormalStatus reports whether the status enum value is in the normal
// operating range (device reachable, value plausible). StopCollect and
// CommunicationError are explicitly not normal.
func IsNormalStatus(s int) bool {
	switch s {
	case StatusNormal, StatusHigher, StatusLower, StatusAbnormalValue,
		StatusConfirm, StatusEvent:
		return true
	}
	return false
}
