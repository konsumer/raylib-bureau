/** The TypeScript side of src/lib/ui.h. */
import { useEffect, useRef, useState, useSyncExternalStore } from 'react'
import { platform } from 'platform'

interface Native {
  state(): unknown
  watch(changed: (state: unknown) => void): void
}
const native = globalThis.__native as unknown as Native

let state = native.state()
const watchers = new Set<() => void>()
native.watch((changed) => {
  state = changed
  for (const watcher of watchers) watcher()
})

function subscribe(watcher: () => void) {
  watchers.add(watcher)
  return () => watchers.delete(watcher)
}

/** The functions that C++ gave with `ui.on()`, and a hook for what it gave to `ui.setState()`. */
export function connect<State, Functions>() {
  return {
    game: native as unknown as Functions,
    useGame: () => useSyncExternalStore(subscribe, () => state) as State
  }
}

/**
 * For a TextField. C++ answers a moment after a key is typed, when there may be another one already. So the
 * field shows what was typed until the game has it too.
 */
export function useTyped(value: string, send: (value: string) => void) {
  const [typed, setTyped] = useState<string | null>(null)
  useEffect(() => {
    if (typed === value) setTyped(null)
  }, [typed, value])
  return {
    value: typed ?? value,
    onValueChange: (next: string) => {
      setTyped(next)
      send(next)
    }
  }
}

/** Saves a value when it changes, and gives `restore` the last one when the game starts. */
export function useSaved<Value>(key: string, value: Value, restore: (value: Value) => void) {
  const isRestored = useRef(false)
  useEffect(() => {
    const storage = platform.storage.persistent
    if (isRestored.current) return storage.setItem(key, JSON.stringify(value))
    isRestored.current = true
    const saved = storage.getItem(key)
    if (saved !== null) restore(JSON.parse(saved))
  }, [value])
}
