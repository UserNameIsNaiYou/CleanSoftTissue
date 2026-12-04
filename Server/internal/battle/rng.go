package battle

import "math/rand"

// rng包装独立确定性随机源，保证同一种子得到同一场战斗
type rng struct {
	source *rand.Rand
}

// newRng按种子构造随机源
func newRng(seed int64) *rng {
	return &rng{source: rand.New(rand.NewSource(seed))}
}

// rollBps按万分比掷点，语义与FMath::RandRange(0, 9999) < ChanceBps一致
func (r *rng) rollBps(chanceBps int) bool {
	if chanceBps <= 0 {
		return false
	}
	if chanceBps >= BasisPointScale {
		return true
	}
	return r.source.Intn(BasisPointScale) < chanceBps
}
