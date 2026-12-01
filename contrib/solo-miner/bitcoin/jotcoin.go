package bitcoin

import "strings"

// Jotcoin - Scrypt PoW chain with Dilithium signatures
type Jotcoin struct{}

func (Jotcoin) ChainName() string {
	return "jotcoin"
}

func (Jotcoin) CoinbaseDigest(coinbase string) (string, error) {
	return DoubleSha256(coinbase)
}

func (Jotcoin) HeaderDigest(header string) (string, error) {
	return ScryptDigest(header)
}

func (Jotcoin) ShareMultiplier() float64 {
	return 65536
}

func (Jotcoin) ValidMainnetAddress(address string) bool {
	return hasJotcoinAddressPrefix(address, "jot1")
}

func (Jotcoin) ValidTestnetAddress(address string) bool {
	return hasJotcoinAddressPrefix(address, "tjot1") ||
		hasJotcoinAddressPrefix(address, "rjot1")
}

func hasJotcoinAddressPrefix(address, prefix string) bool {
	lower := strings.ToLower(address)
	if address != lower && address != strings.ToUpper(address) {
		return false
	}
	// A 32-byte witness program has 52 data characters, plus the
	// witness version and six checksum characters.
	return len(address) == len(prefix)+59 && strings.HasPrefix(lower, prefix)
}

func (Jotcoin) MinimumConfirmations() uint {
	return 400
}
