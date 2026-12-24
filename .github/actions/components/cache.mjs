// The finished components of a firmware (scripts/components.py) in the Actions cache, one entry each, so a run
// downloads only what it needs and saves only what it built. action.yml runs both functions.
import { existsSync, readdirSync } from 'node:fs'
import * as cache from '@actions/cache'

const directory = process.env.COMPONENT_CACHE
const entry = (file) => ({ paths: [`${directory}/${file}`], key: `component-${file.replace(/\.tar\.zst$/, '')}` })

export async function restore({ core, exec, table, use, cold }) {
  const components = async (...args) =>
    (await exec.getExecOutput('python3', ['scripts/components.py', table, ...args], { silent: true })).stdout.trim()
  const files = new Map((await components('keys')).split('\n').map((line) => {
    const [name, key] = line.split(' ')
    return [name, `${name}-${key}.tar.zst`]
  }))
  const have = new Set()
  if (!cold) {
    await Promise.all([...files].map(async ([name, file]) => {
      const { paths, key } = entry(file)
      if (await cache.restoreCache(paths, key, [], { lookupOnly: true })) have.add(name)
    }))
  }
  let plan
  for (;;) {
    plan = JSON.parse(await components('plan', '--for', use, `--have=${[...have].join()}`))
    const missing = plan.restore.filter((name) => !existsSync(`${directory}/${files.get(name)}`))
    if (!missing.length) break
    await Promise.all(missing.map(async (name) => {
      const { paths, key } = entry(files.get(name))
      // An entry can be evicted between the lookup and the download: build it then.
      if (!await cache.restoreCache(paths, key)) have.delete(name)
    }))
  }
  core.setOutput('build', plan.build.join(' '))
  core.setOutput('compiler', plan.external.includes('compiler'))
  core.setOutput('restored', plan.restore.map((name) => files.get(name)).join(' '))
  await core.summary.addRaw(`**${table}**: built ${plan.build.join(', ') || 'nothing'}; ` +
    `from the cache ${plan.restore.join(', ') || 'nothing'}`, true).addEOL().write()
}

export async function save({ core, restored }) {
  const known = new Set(restored.split(' '))
  const files = existsSync(directory) ? readdirSync(directory) : []
  await Promise.all(files.filter((file) => file.endsWith('.tar.zst') && !known.has(file)).map(async (file) => {
    const { paths, key } = entry(file)
    // Another run can have saved the same component meanwhile: saveCache only warns.
    await cache.saveCache(paths, key)
    core.info(`Saved ${key}`)
  }))
}
