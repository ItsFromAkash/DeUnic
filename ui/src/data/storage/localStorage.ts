export function createLocalStorage<T>(key: string, defaultValue: T) {
  let cached: T | null = null

  function get(): T {
    if (cached !== null) return cached
    try {
      const stored = window.localStorage.getItem(key)
      if (stored) {
        cached = JSON.parse(stored)
        return cached as T
      }
    } catch {
      // Ignore parse errors
    }
    return defaultValue
  }

  function set(value: T): void {
    cached = value
    try {
      window.localStorage.setItem(key, JSON.stringify(value))
    } catch {
      // Ignore storage errors
    }
  }

  function remove(): void {
    cached = null
    try {
      window.localStorage.removeItem(key)
    } catch {
      // Ignore storage errors
    }
  }

  return { get, set, remove }
}