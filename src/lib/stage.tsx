/** What every UI needs around it: the game behind it, a gamepad, sounds, and a notice for an edit that fails. */
import type { ReactNode } from 'react'
import { Frame } from 'bureau/kit/Bureau.tsx'
import { useGamepadDriver, useGamepadSpatialNavigation } from 'bureau/kit/input/useGamepad.ts'
import { RefreshNotice } from 'bureau/kit/refresh/RefreshNotice.tsx'
import { setKitSoundPlayer } from 'bureau/kit/sounds.ts'
import { Box } from 'bureau/primitives'

interface Native {
  playSound(name: string): void
  setSurface(node: number): void
}
const native = globalThis.__native as unknown as Native

setKitSoundPlayer((sound) => native.playSound(sound))

export function Stage({ children }: { children: ReactNode }) {
  useGamepadDriver(true)
  useGamepadSpatialNavigation()
  return (
    <Frame>
      {/* every Layer goes in the box with this id */}
      <Box id='ui-root' width='100%' height='100%'>
        {/* what the pointer does in this one is `ui.pointer` in C++ */}
        <Box width='100%' height='100%' nodeRef={(node) => native.setSurface(node?.id ?? 0)} />
        {children}
      </Box>
      {globalThis.__refresh && <RefreshNotice runtime={globalThis.__refresh} />}
    </Frame>
  )
}
