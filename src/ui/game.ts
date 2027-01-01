/** What the UI and src/main.cpp know of each other. */
import { connect } from '../lib/connect.ts'

/** What C++ gives to `ui.setState()`. */
interface State {
  name: string
  color: string
  speed: number
  isOpen: boolean
  fps: number
}

/** What C++ does in `ui.on()`. */
interface Functions {
  setName(name: string): void
  setColor(color: string): void
  setSpeed(speed: number): void
  setOpen(isOpen: boolean): void
}

export const { game, useGame } = connect<State, Functions>()
