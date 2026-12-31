#!/usr/bin/env node
// Tripo API v3로 캐릭터 부위 모델을 생성하고 GLB를 내려받습니다.
//
// 사용법 (tools/tripo 기준 경로):
//   node tools/tripo/tripo_generate.mjs --list
//   node tools/tripo/tripo_generate.mjs --part armorA_helmet --dry-run      # 요청 본문만 출력(크레딧 없음)
//   node tools/tripo/tripo_generate.mjs --part armorA_helmet --variants 2   # 시안 2개 생성
//   node tools/tripo/tripo_generate.mjs --part armorA_helmet --resume       # 기록된 작업을 다시 확인하고 받기만 함
//
// API 키는 환경변수 TRIPO_API_KEY에서만 읽습니다. 파일에 저장하지 마세요.

import { readFile, writeFile, mkdir, access } from "node:fs/promises";
import { dirname, join, resolve, extname } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = dirname(fileURLToPath(import.meta.url));
const API = "https://openapi.tripo3d.ai/v3";
const POLL_MS = 5000;
const TIMEOUT_MS = 20 * 60 * 1000;
const TERMINAL = new Set(["success", "failed", "cancelled", "banned", "expired"]);
const ENDPOINT = {
  text: "/generation/text-to-model",
  image: "/generation/image-to-model",
  multiview: "/generation/multiview-to-model",
};
const VIEWS = ["front", "left", "back", "right"];

function parseArgs(argv) {
  const args = { variants: 1 };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a === "--part") args.part = argv[++i];
    else if (a === "--variants") args.variants = Math.max(1, parseInt(argv[++i], 10) || 1);
    else if (a === "--dry-run") args.dryRun = true;
    else if (a === "--resume") args.resume = true;
    else if (a === "--list") args.list = true;
    else if (a === "--config") args.config = argv[++i];
    else throw new Error(`알 수 없는 옵션: ${a}`);
  }
  return args;
}

async function exists(p) {
  try { await access(p); return true; } catch { return false; }
}

async function loadConfig(path) {
  const config = JSON.parse(await readFile(path, "utf8"));
  if (!config.parts) throw new Error(`${path}에 parts가 없습니다.`);
  return config;
}

class TripoError extends Error {
  constructor(body, httpStatus) {
    const hint = body?.code === 2010 ? " (크레딧 잔액 부족: Tripo 콘솔에서 충전하세요)" : "";
    super(`Tripo 오류 code=${body?.code} http=${httpStatus}: ${body?.message ?? "응답 없음"}${hint}` +
      (body?.suggestion ? `\n  제안: ${body.suggestion}` : "") +
      (body?.request_id ? `\n  request_id: ${body.request_id}` : ""));
  }
}

async function api(key, method, path, body) {
  const headers = { Authorization: `Bearer ${key}` };
  let payload;
  if (body instanceof FormData) payload = body;
  else if (body) { headers["Content-Type"] = "application/json"; payload = JSON.stringify(body); }
  const res = await fetch(API + path, { method, headers, body: payload });
  const text = await res.text();
  let json;
  try { json = JSON.parse(text); } catch { throw new Error(`Tripo 응답을 해석할 수 없습니다 (http ${res.status}): ${text.slice(0, 300)}`); }
  if (!res.ok || json.code !== 0) throw new TripoError(json, res.status);
  return json.data;
}

async function upload(key, file) {
  const bytes = await readFile(file);
  const type = { ".png": "image/png", ".jpg": "image/jpeg", ".jpeg": "image/jpeg", ".webp": "image/webp" }[extname(file).toLowerCase()];
  if (!type) throw new Error(`지원하지 않는 이미지 형식: ${file} (png/jpg/webp)`);
  const form = new FormData();
  form.append("file", new Blob([bytes], { type }), file.split(/[\\/]/).pop());
  const data = await api(key, "POST", "/files", form);
  console.log(`  업로드: ${file} -> ${data.file_token}`);
  return data.file_token;
}

// 요청 본문을 만듭니다. upload가 null이면(dry-run) 파일 경로를 그대로 넣습니다.
async function buildRequest(config, partName, uploadFn) {
  const part = config.parts[partName];
  if (!part) throw new Error(`parts.json에 '${partName}'이 없습니다. --list로 확인하세요.`);
  const mode = part.mode;
  if (!ENDPOINT[mode]) throw new Error(`${partName}: mode는 text / image / multiview 중 하나여야 합니다.`);

  const body = { ...config.defaults, ...part.options };
  const resolveInput = async (rel) => {
    const abs = resolve(ROOT, rel);
    if (!(await exists(abs))) throw new Error(`${partName}: 입력 이미지가 없습니다: ${abs}`);
    return uploadFn ? uploadFn(abs) : abs;
  };

  if (mode === "text") {
    if (!part.prompt) throw new Error(`${partName}: text 모드에는 prompt가 필요합니다.`);
    body.prompt = [config.stylePrompt, part.prompt].filter(Boolean).join(" ").slice(0, 1024);
    const negative = part.negative_prompt ?? config.negativePrompt;
    if (negative) body.negative_prompt = negative.slice(0, 255);
  } else if (mode === "image") {
    if (!part.image) throw new Error(`${partName}: image 모드에는 image가 필요합니다.`);
    body.input = await resolveInput(part.image);
  } else {
    const views = part.views ?? {};
    if (!views.front) throw new Error(`${partName}: multiview에는 front 이미지가 반드시 필요합니다.`);
    const inputs = [];
    for (const v of VIEWS) if (views[v]) inputs.push({ [v]: await resolveInput(views[v]) });
    if (inputs.length < 2) throw new Error(`${partName}: multiview에는 이미지가 2장 이상 필요합니다.`);
    body.inputs = inputs;
  }
  return { endpoint: ENDPOINT[mode], body };
}

async function pollTask(key, taskId) {
  const start = Date.now();
  let last = "";
  while (true) {
    const task = await api(key, "GET", `/tasks/${taskId}`);
    const line = `  ${taskId}: ${task.status} ${task.progress ?? 0}%`;
    if (line !== last) { console.log(line); last = line; }
    if (TERMINAL.has(task.status)) return task;
    if (Date.now() - start > TIMEOUT_MS) throw new Error(`${taskId}: ${TIMEOUT_MS / 60000}분 안에 끝나지 않았습니다. 나중에 --resume으로 다시 확인하세요.`);
    await new Promise((r) => setTimeout(r, POLL_MS));
  }
}

async function download(url, dest) {
  const res = await fetch(url);
  if (!res.ok) throw new Error(`다운로드 실패 (http ${res.status}): ${url}`);
  await writeFile(dest, Buffer.from(await res.arrayBuffer()));
  console.log(`  저장: ${dest}`);
}

async function collect(task, dir, partName, variant) {
  if (task.status !== "success") {
    console.error(`  실패: ${task.status} ${task.error_code ?? ""} ${task.error_message ?? ""}`);
    return false;
  }
  if (task.files_expired) {
    console.error(`  ${task.task_id}: 결과 파일 보관 기간(7일)이 지났습니다. 다시 생성해야 합니다.`);
    return false;
  }
  const out = task.output ?? {};
  const vdir = join(dir, `v${variant}`);
  await mkdir(vdir, { recursive: true });
  if (out.model_url) await download(out.model_url, join(vdir, `${partName}${extname(new URL(out.model_url).pathname) || ".glb"}`));
  else console.error("  output.model_url이 없습니다. 응답을 task.json에서 확인하세요.");
  if (out.rendered_image_url) await download(out.rendered_image_url, join(vdir, `preview${extname(new URL(out.rendered_image_url).pathname) || ".webp"}`));
  await writeFile(join(vdir, "task.json"), JSON.stringify(task, null, 2));
  if (task.credits_consumed != null) console.log(`  사용 크레딧: ${task.credits_consumed}`);
  return true;
}

async function main() {
  const args = parseArgs(process.argv.slice(2));
  const config = await loadConfig(args.config ? resolve(args.config) : join(ROOT, "parts.json"));

  if (args.list || !args.part) {
    console.log("부위 목록 (--part <이름>):");
    for (const [name, p] of Object.entries(config.parts)) console.log(`  ${name.padEnd(16)} ${p.mode.padEnd(9)} ${p.note ?? ""}`);
    return;
  }

  if (args.dryRun) {
    const { endpoint, body } = await buildRequest(config, args.part, null);
    console.log(`POST ${API}${endpoint}  (x${args.variants})\n${JSON.stringify(body, null, 2)}`);
    return;
  }

  const key = process.env.TRIPO_API_KEY;
  if (!key) throw new Error("환경변수 TRIPO_API_KEY가 없습니다. Tripo 콘솔에서 만든 키를 직접 설정하세요.");

  const dir = join(ROOT, "out", args.part);
  await mkdir(dir, { recursive: true });
  const logPath = join(dir, "tasks.json");
  const log = (await exists(logPath)) ? JSON.parse(await readFile(logPath, "utf8")) : [];
  const saveLog = () => writeFile(logPath, JSON.stringify(log, null, 2));

  let targets;
  if (args.resume) {
    targets = log;
    if (!targets.length) throw new Error(`${logPath}에 기록된 작업이 없습니다.`);
  } else {
    const tokens = new Map();
    const uploadOnce = async (abs) => { if (!tokens.has(abs)) tokens.set(abs, await upload(key, abs)); return tokens.get(abs); };
    const { endpoint, body } = await buildRequest(config, args.part, uploadOnce);
    targets = [];
    for (let i = 0; i < args.variants; i++) {
      const variantBody = { ...body };
      // 시안마다 다른 결과가 나오도록 seed를 바꿉니다(설정에 seed가 있으면 그 값을 기준으로).
      if (args.variants > 1) variantBody.model_seed = (body.model_seed ?? Math.floor(Math.random() * 1e6)) + i;
      const data = await api(key, "POST", endpoint, variantBody);
      const entry = { task_id: data.task_id, variant: log.length + 1, created: new Date().toISOString() };
      log.push(entry); targets.push(entry);
      await saveLog();
      console.log(`작업 생성: ${args.part} v${entry.variant} -> ${data.task_id}`);
    }
  }

  let ok = 0;
  for (const entry of targets) {
    console.log(`확인 중: ${args.part} v${entry.variant}`);
    const task = await pollTask(key, entry.task_id);
    entry.status = task.status;
    await saveLog();
    if (await collect(task, dir, args.part, entry.variant)) ok++;
  }
  console.log(`완료: ${ok}/${targets.length}개 받음 -> ${dir}`);
  if (ok < targets.length) process.exitCode = 1;
}

main().catch((e) => { console.error(e.message); process.exitCode = 1; });
