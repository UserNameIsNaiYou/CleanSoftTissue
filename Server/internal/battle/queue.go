package battle

import "math"

// queueEntry表示行动队列里的一条记录
type queueEntry struct {
	team      Team
	unit      *unit
	actionTag string
	remaining float64
	speed     float64
	sequence  int64
	immediate bool
}

// higherPriority判断候选条目是否比参照条目优先级更高
func higherPriority(candidate *queueEntry, reference *queueEntry) bool {
	if math.Abs(candidate.remaining-reference.remaining) > TimeEpsilon {
		return candidate.remaining < reference.remaining
	}
	if candidate.immediate != reference.immediate {
		return candidate.immediate
	}
	if candidate.immediate && reference.immediate {
		candidateDeath := isDeathTag(candidate.actionTag)
		referenceDeath := isDeathTag(reference.actionTag)
		if candidateDeath != referenceDeath {
			return candidateDeath
		}
	}
	return candidate.sequence < reference.sequence
}

// isValidEntry判断队列条目是否合法
func isValidEntry(entry *queueEntry) bool {
	if entry.team == TeamInvalid || entry.actionTag == "" {
		return false
	}
	if !isFinite(entry.remaining) || entry.remaining < 0 {
		return false
	}
	if !isFinite(entry.speed) || entry.speed < 0 {
		return false
	}
	if entry.remaining > 0 && entry.speed <= 0 {
		return false
	}
	return true
}
