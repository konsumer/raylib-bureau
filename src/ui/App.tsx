/** The UI. Run `deno run dev`, change something in here, and save it. */
import { Button, CloseButton, GroupBox, KeyRow, StatusBar, Window } from 'bureau/kit/Bureau.tsx'
import { TextField } from 'bureau/kit/TextField.tsx'
import { Box, Layer, Text } from 'bureau/primitives'
import { useSaved, useTyped } from '../lib/connect.ts'
import { game, useGame } from './game.ts'

/** Each as C++ knows it, and by its name in Bureau's palette. */
const COLORS = [
  { hex: '#d95763', ink: 'db32-red-pink' },
  { hex: '#df7126', ink: 'db32-orange-burnt' },
  { hex: '#fbf236', ink: 'db32-yellow-bright' },
  { hex: '#6abe30', ink: 'db32-green' },
  { hex: '#639bff', ink: 'db32-blue-sky' }
] as const

export function App() {
  const { name, color, isOpen, fps } = useGame()
  useSaved('name', name, game.setName)
  useSaved('color', color, game.setColor)

  return (
    <>
      {/* this one is in the world, over the cube */}
      <Layer stacking='world' anchor={{ kind: 'world', x: 0, y: 1.3, z: 0, centered: true }} passThrough>
        <Button navigable size='compact' pressed={isOpen} onPress={() => game.setOpen(!isOpen)}>
          {name || '…'}
        </Button>
      </Layer>

      {/* and this one on the screen */}
      <Layer stacking='hud' cover passThrough>
        <Box direction='column' height='100%' passThrough>
          <Box grow={1} padding={12} align='start' passThrough>
            {isOpen && <CubeWindow />}
          </Box>
          <StatusBar pills={[{ key: 'fps', label: `${fps} FPS` }]}>Click the cube, drag it, or scroll.</StatusBar>
        </Box>
      </Layer>
    </>
  )
}

function CubeWindow() {
  const { name, color, speed } = useGame()
  return (
    <Window title={name} width={320} titleBarExtras={<CloseButton navigable label='Close' onPress={() => game.setOpen(false)} />}>
      <Box direction='column' gap={12} padding={12}>
        <GroupBox legend='Name'>
          <TextField maxLength={20} {...useTyped(name, game.setName)} />
        </GroupBox>
        <GroupBox legend='Color'>
          <KeyRow>
            {COLORS.map(({ hex, ink }) => (
              <Button key={hex} navigable label={hex} pressed={hex === color} onPress={() => game.setColor(hex)}>
                <Box width={14} height={14} fill={ink} />
              </Button>
            ))}
          </KeyRow>
        </GroupBox>
        <GroupBox legend='Speed'>
          <KeyRow>
            <Button navigable mark='minus' label='Slower' onPress={() => game.setSpeed(speed - 15)} />
            <Box width={48} justify='center'>
              <Text typeStyle='ui-18-figures-solid'>{String(speed)}</Text>
            </Box>
            <Button navigable mark='plus' label='Faster' onPress={() => game.setSpeed(speed + 15)} />
          </KeyRow>
        </GroupBox>
      </Box>
    </Window>
  )
}
