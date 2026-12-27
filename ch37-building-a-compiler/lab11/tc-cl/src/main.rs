// tc-cl - Lab 11: a Cranelift back end for tc.  Reads the .tir text that `tc --emit-tir` prints,
// builds one Cranelift function per Tiny function, and writes an ELF object file.
//     tc --emit-tir prog.tiny > prog.tir && tc-cl prog.tir prog.o && gcc -o prog prog.o
// Tiny's phis become Cranelift block parameters; every other value goes through cranelift-frontend's
// Variables, which rebuild SSA themselves, so the order we visit blocks in does not matter.
use cranelift_codegen::ir::{condcodes::IntCC, types::I64, types::I8, AbiParam, BlockArg, InstBuilder, MemFlagsData,
                            StackSlotData, StackSlotKind, UserFuncName};
use cranelift_codegen::settings::{self, Configurable};
use cranelift_frontend::{FunctionBuilder, FunctionBuilderContext, Variable};
use cranelift_module::{default_libcall_names, DataDescription, Linkage, Module};
use cranelift_object::{ObjectBuilder, ObjectModule};
use std::collections::HashMap;

struct Func { name: String, frame: u32, params: Vec<i64>, blocks: Vec<(i64, Vec<Vec<String>>)> }

fn num(s: &str) -> i64 { s.parse().unwrap_or_else(|_| panic!("bad number {s}")) }

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 { eprintln!("usage: tc-cl prog.tir prog.o"); std::process::exit(2); }
    let text = std::fs::read_to_string(&args[1]).expect("cannot read input");

    // 1. Parse the .tir file into globals, strings and functions.
    let (mut globals, mut strings, mut funcs) = (vec![], vec![], Vec::<Func>::new());
    for line in text.lines() {
        let w: Vec<String> = line.split_whitespace().map(String::from).collect();
        match w[0].as_str() {
            "global" => globals.push((w[1].clone(), num(&w[2]) as usize)),
            "string" => strings.push((0..w[2].len()).step_by(2).map(|i| u8::from_str_radix(&w[2][i..i + 2], 16).unwrap()).collect::<Vec<u8>>()),
            "func" => funcs.push(Func { name: w[1].clone(), frame: num(&w[2]) as u32, params: w[4..].iter().map(|s| num(s)).collect(), blocks: vec![] }),
            "block" => funcs.last_mut().unwrap().blocks.push((num(&w[1]), vec![])),
            "end" => {}
            _ => funcs.last_mut().unwrap().blocks.last_mut().unwrap().1.push(w),
        }
    }

    // 2. A module for the host machine, optimising ("speed") like the other -O builds in this chapter.
    let mut flags = settings::builder();
    flags.set("opt_level", "speed").unwrap();
    flags.set("is_pic", "true").unwrap();
    let isa = cranelift_native::builder().unwrap().finish(settings::Flags::new(flags)).unwrap();
    let mut module = ObjectModule::new(ObjectBuilder::new(isa, "tiny", default_libcall_names()).unwrap());

    let mut data_ids = HashMap::new();
    for (name, size) in &globals {
        let id = module.declare_data(name, Linkage::Export, true, false).unwrap();
        let mut d = DataDescription::new(); d.define_zeroinit(*size); d.set_align(8);
        module.define_data(id, &d).unwrap();
        data_ids.insert(name.clone(), id);
    }
    let mut str_ids = vec![];
    for (i, bytes) in strings.iter().enumerate() {
        let id = module.declare_data(&format!(".L.str.{i}"), Linkage::Local, false, false).unwrap();
        let mut d = DataDescription::new(); d.define(bytes.clone().into_boxed_slice());
        module.define_data(id, &d).unwrap();
        str_ids.push(id);
    }
    // Every Tiny function takes and returns i64s.  External functions (printf, putchar) are declared
    // on first call with the number of arguments that call passes.
    let sig = |m: &ObjectModule, n: usize| { let mut s = m.make_signature(); for _ in 0..n { s.params.push(AbiParam::new(I64)); } s.returns.push(AbiParam::new(I64)); s };
    let mut func_ids = HashMap::new();
    for f in &funcs { func_ids.insert(f.name.clone(), module.declare_function(&f.name, Linkage::Export, &sig(&module, f.params.len())).unwrap()); }

    // 3. Translate each function.
    let mut ctx = module.make_context();
    let mut fctx = FunctionBuilderContext::new();
    let fe = module.isa().frontend_config();
    for f in &funcs {
        ctx.func.signature = sig(&module, f.params.len());
        ctx.func.name = UserFuncName::user(0, func_ids[&f.name].as_u32());
        let mut b = FunctionBuilder::new(&mut ctx.func, &mut fctx);
        let mut vars: HashMap<i64, Variable> = HashMap::new();
        let mut var = |b: &mut FunctionBuilder, v: i64| *vars.entry(v).or_insert_with(|| b.declare_var(I64));
        let blocks: HashMap<i64, _> = f.blocks.iter().map(|(id, _)| (*id, b.create_block())).collect();
        // phis of each block, in order: (dst, [(pred block, value)])
        let phis: HashMap<i64, Vec<(i64, Vec<(i64, i64)>)>> = f.blocks.iter().map(|(id, ins)| (*id, ins.iter().filter(|w| w[0] == "phi")
            .map(|w| (num(&w[1]), (0..num(&w[2]) as usize).map(|k| (num(&w[3 + 2 * k]), num(&w[4 + 2 * k]))).collect())).collect())).collect();
        let slot = if f.frame > 0 { Some(b.create_sized_stack_slot(StackSlotData::new(StackSlotKind::ExplicitSlot, f.frame, 4))) } else { None };

        let entry = b.create_block();                     // Cranelift's entry block holds the parameters
        b.append_block_params_for_function_params(entry);
        b.switch_to_block(entry);
        for (k, p) in f.params.iter().enumerate() { let v = b.block_params(entry)[k]; let x = var(&mut b, *p); b.def_var(x, v); }
        b.ins().jump(blocks[&f.blocks[0].0], &[]);

        for (id, ins) in &f.blocks {
            let blk = blocks[id];
            b.switch_to_block(blk);
            for (dst, _) in &phis[id] { let p = b.append_block_param(blk, I64); let x = var(&mut b, *dst); b.def_var(x, p); }
            // the arguments a branch from this block passes to target t: one per phi in t
            let edge = |b: &mut FunctionBuilder, var: &mut dyn FnMut(&mut FunctionBuilder, i64) -> Variable, t: i64| -> Vec<BlockArg> {
                phis[&t].iter().map(|(_, ins)| { let v = ins.iter().find(|(p, _)| p == id).unwrap().1; let x = var(b, v); BlockArg::Value(b.use_var(x)) }).collect() };
            for w in ins {
                let n = |i: usize| num(&w[i]);
                let mut get = |b: &mut FunctionBuilder, v: i64| { let x = var(b, v); b.use_var(x) };
                let result = match w[0].as_str() {
                    "phi" => None,
                    "const" => Some(b.ins().iconst(I64, n(2))),
                    "copy" => Some(get(&mut b, n(2))),
                    "add" | "sub" | "mul" | "div" | "mod" | "eq" | "ne" | "lt" | "le" | "gt" | "ge" => {
                        let (x, y) = (get(&mut b, n(2)), get(&mut b, n(3)));
                        let cmp = |b: &mut FunctionBuilder, cc| { let c = b.ins().icmp(cc, x, y); b.ins().uextend(I64, c) };
                        Some(match w[0].as_str() {
                            "add" => b.ins().iadd(x, y), "sub" => b.ins().isub(x, y), "mul" => b.ins().imul(x, y),
                            "div" => b.ins().sdiv(x, y), "mod" => b.ins().srem(x, y),
                            "eq" => cmp(&mut b, IntCC::Equal), "ne" => cmp(&mut b, IntCC::NotEqual),
                            "lt" => cmp(&mut b, IntCC::SignedLessThan), "le" => cmp(&mut b, IntCC::SignedLessThanOrEqual),
                            "gt" => cmp(&mut b, IntCC::SignedGreaterThan), _ => cmp(&mut b, IntCC::SignedGreaterThanOrEqual) })
                    }
                    "neg" => { let x = get(&mut b, n(2)); Some(b.ins().ineg(x)) }
                    "not" => { let x = get(&mut b, n(2)); let c = b.ins().icmp_imm_s(IntCC::Equal, x, 0); Some(b.ins().uextend(I64, c)) }
                    "sext8" => { let x = get(&mut b, n(2)); let t = b.ins().ireduce(I8, x); Some(b.ins().sextend(I64, t)) }
                    "slot" => Some(b.ins().stack_addr(I64, slot.unwrap(), n(2) as i32)),
                    "addr" => { let gv = module.declare_data_in_func(data_ids[&w[2]], b.func); Some(b.ins().symbol_value(I64, gv)) }
                    "straddr" => { let gv = module.declare_data_in_func(str_ids[n(2) as usize], b.func); Some(b.ins().symbol_value(I64, gv)) }
                    "load" => { let a = get(&mut b, n(3)); Some(if n(1) == 1 { b.ins().sload8(I64, MemFlagsData::new(), a, 0) } else { b.ins().load(I64, MemFlagsData::new(), a, 0) }) }
                    "store" => { let (a, v) = (get(&mut b, n(2)), get(&mut b, n(3)));
                                 if n(1) == 1 { b.ins().istore8(MemFlagsData::new(), v, a, 0); } else { b.ins().store(MemFlagsData::new(), v, a, 0); } None }
                    "call" => {
                        let nargs = n(3) as usize;
                        let id = *func_ids.entry(w[2].clone()).or_insert_with(|| module.declare_function(&w[2], Linkage::Import, &sig(&module, nargs)).unwrap());
                        let fr = module.declare_func_in_func(id, b.func);
                        let a: Vec<_> = (0..nargs).map(|k| get(&mut b, n(4 + k))).collect();
                        let call = b.ins().call(fr, &a);
                        if n(1) >= 0 { Some(b.inst_results(call)[0]) } else { None }
                    }
                    "jmp" => { let a = edge(&mut b, &mut var, n(1)); b.ins().jump(blocks[&n(1)], &a); None }
                    "br" => { let c = get(&mut b, n(1)); let (t, e) = (edge(&mut b, &mut var, n(2)), edge(&mut b, &mut var, n(3)));
                              b.ins().brif(c, blocks[&n(2)], &t, blocks[&n(3)], &e); None }
                    "ret" => { let v = if n(1) >= 0 { get(&mut b, n(1)) } else { b.ins().iconst(I64, 0) }; b.ins().return_(&[v]); None }
                    op => panic!("unknown instruction {op}"),
                };
                if let Some(v) = result { let x = var(&mut b, n(if w[0] == "load" { 2 } else { 1 })); b.def_var(x, v); }   // "load size dst a"
            }
        }
        b.seal_all_blocks();
        b.finalize(fe);
        if std::env::var_os("TCCL_DUMP").is_some() { eprintln!("{}", ctx.func.display()); }
        module.define_function(func_ids[&f.name], &mut ctx).unwrap_or_else(|e| panic!("{}: {e:?}\n{}", f.name, ctx.func.display()));
        module.clear_context(&mut ctx);
    }
    std::fs::write(&args[2], module.finish().emit().unwrap()).unwrap();
}
