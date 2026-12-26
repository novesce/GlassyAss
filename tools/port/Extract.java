// SPDX-License-Identifier: GPL-3.0-only
// Host-only javac front end. Extract maximal scalar expressions from the
// actual APK sources. Never rewrite callbacks or synthesize JNI per scalar.
import com.sun.source.tree.*;
import com.sun.source.util.*;
import java.io.*;
import java.nio.file.*;
import java.util.*;
import javax.lang.model.element.*;
import javax.lang.model.type.TypeKind;
import javax.tools.*;

final class Extract extends TreePathScanner<Void, Void> {
    static final int LANES = 8, ROWS = 16384;
    final Trees trees;
    final StringBuilder header = new StringBuilder(), java = new StringBuilder(),
        oracle = new StringBuilder(), nativeCalls = new StringBuilder(),
        inventory = new StringBuilder("file\tline\tmethod\tstatus\tkernels\n"),
        index = new StringBuilder("kernel\tfile\tline\tmethod\tinputs\tjava\n");
    String file, method;
    int kernels, methods, bodies, bindings;
    Extract(Trees trees) { this.trees = trees; }

    // An unsupported parent does not disqualify pure arithmetic in its children.
    private static final class Unsupported extends RuntimeException {
        Unsupported() { super(null, null, false, false); }
    }
    static String ctype(TypeKind t) {
        return switch (t) {
            case BOOLEAN -> "bool";
            case INT -> "int32_t";
            case FLOAT -> "float";
            default -> throw new Unsupported();
        };
    }
    int line(Tree node) {
        var unit = getCurrentPath().getCompilationUnit();
        return (int)unit.getLineMap().getLineNumber(trees.getSourcePositions().getStartPosition(unit,node));
    }

    final class Kernel {
        final Map<String, VariableElement> inputs = new LinkedHashMap<>();
        final Map<String, VariableElement> constants = new LinkedHashMap<>();
        boolean captures;
        int operations;
        TypeKind kind(TreePath path) {
            var type = trees.getTypeMirror(path);
            if (type == null) throw new Unsupported();
            ctype(type.getKind());
            return type.getKind();
        }
        String emit(TreePath path) {
            Tree node = path.getLeaf();
            TypeKind k = kind(path);
            if (node instanceof LiteralTree l) {
                if (k == TypeKind.FLOAT) return Float.toHexString((Float)l.getValue()) + "f";
                return l.toString();
            }
            if (node instanceof IdentifierTree id) {
                if (!(trees.getElement(path) instanceof VariableElement v)
                        || v.getModifiers().contains(Modifier.VOLATILE)) throw new Unsupported();
                String name = id.toString();
                if (v.getConstantValue() != null) {
                    constants.put(name,v);
                    return switch (k) {
                        case FLOAT -> Float.toHexString((Float)v.getConstantValue()) + "f";
                        case INT -> "((int32_t)" + v.getConstantValue() + ")";
                        default -> v.getConstantValue().toString();
                    };
                }
                if (v.getKind() == ElementKind.FIELD) captures = true;
                inputs.put(name,v);
                if (inputs.size() > LANES) throw new Unsupported();
                return "p" + new ArrayList<>(inputs.keySet()).indexOf(name);
            }
            if (node instanceof ParenthesizedTree p) return emit(new TreePath(path,p.getExpression()));
            operations++;
            String op = switch (node.getKind()) {
                case PLUS, UNARY_PLUS -> "+";
                case MINUS, UNARY_MINUS -> "-";
                case MULTIPLY -> "*";
                case DIVIDE -> "/";
                case REMAINDER -> "%";
                case AND -> "&";
                case OR -> "|";
                case XOR -> "^";
                case LOGICAL_COMPLEMENT -> "!";
                case BITWISE_COMPLEMENT -> "~";
                case LEFT_SHIFT -> "<<";
                case RIGHT_SHIFT, UNSIGNED_RIGHT_SHIFT -> ">>";
                case CONDITIONAL_AND -> "&&";
                case CONDITIONAL_OR -> "||";
                case EQUAL_TO -> "==";
                case NOT_EQUAL_TO -> "!=";
                case GREATER_THAN -> ">";
                case LESS_THAN -> "<";
                case GREATER_THAN_EQUAL -> ">=";
                case LESS_THAN_EQUAL -> "<=";
                default -> "";
            };
            if (node instanceof ConditionalExpressionTree t)
                return "(" + emit(new TreePath(path,t.getCondition())) + " ? "
                    + emit(new TreePath(path,t.getTrueExpression())) + " : "
                    + emit(new TreePath(path,t.getFalseExpression())) + ")";
            if (node instanceof TypeCastTree t) {
                var inner = new TreePath(path,t.getExpression());
                String x = emit(inner);
                if (k == TypeKind.INT && kind(inner) == TypeKind.FLOAT) return "gp_cast(" + x + ")";
                return "((" + ctype(k) + ")(" + x + "))";
            }
            if (node instanceof MethodInvocationTree fn) {
                if (!(trees.getElement(path) instanceof ExecutableElement m)
                        || !m.getEnclosingElement().toString().equals("java.lang.Math")
                        || !fn.getMethodSelect().toString().startsWith("Math.")) throw new Unsupported();
                String name = switch (m.getSimpleName().toString()) {
                    case "abs" -> k == TypeKind.FLOAT ? "fabsf" : "gp_abs";
                    case "round" -> "gp_round";
                    case "min", "max" -> (k == TypeKind.FLOAT ? "gp_f" : "gp_") + m.getSimpleName();
                    default -> throw new Unsupported();
                };
                var args = new StringJoiner(", ");
                for (var a : fn.getArguments()) args.add(emit(new TreePath(path,a)));
                return name + "(" + args + ")";
            }
            if (op.isEmpty()) throw new Unsupported();
            if (node instanceof UnaryTree u) {
                String x = emit(new TreePath(path,u.getExpression()));
                if (op.equals("-") && k == TypeKind.INT) return "((int32_t)(0u - (uint32_t)(" + x + ")))";
                return "(" + op + "(" + x + "))";
            }
            if (!(node instanceof BinaryTree b)) throw new Unsupported();
            String a = emit(new TreePath(path,b.getLeftOperand()));
            String z = emit(new TreePath(path,b.getRightOperand()));
            // Java signed arithmetic wraps. Signed overflow in C/C++ does not.
            if (k == TypeKind.INT && Set.of("+","-","*").contains(op))
                return "((int32_t)((uint32_t)(" + a + ") " + op + " (uint32_t)(" + z + ")))";
            if (op.equals("<<") || op.equals(">>")) {
                String cast = node.getKind() == Tree.Kind.RIGHT_SHIFT ? "int32_t" : "uint32_t";
                return "((int32_t)((" + cast + ")(" + a + ") " + op + " ((" + z + ") & 31)))";
            }
            // Do not lose integer exceptions, or introduce INT_MIN / -1 UB.
            if (op.equals("/") || op.equals("%")) {
                if (k == TypeKind.FLOAT && op.equals("%")) throw new Unsupported();
                if (k == TypeKind.INT && (!(b.getRightOperand() instanceof LiteralTree l)
                        || !(l.getValue() instanceof Integer divisor) || divisor <= 0)) throw new Unsupported();
            }
            return "(" + a + " " + op + " " + z + ")";
        }
    }

    private boolean whole;
    private int direct;
    @Override public Void visitMethod(MethodTree m, Void unused) {
        if (trees.getSourcePositions().getEndPosition(getCurrentPath().getCompilationUnit(),m) < 0)
            return null; // javac-inserted constructor
        String previous = method;
        boolean wasWhole = whole;
        method = m.getName().toString();
        whole = false;
        int outer = direct;
        direct = 0;
        boolean binding = m.getModifiers().getFlags().contains(Modifier.NATIVE);
        if (binding) bindings++;
        methods++;
        scan(m.getBody(),null);
        if (whole) bodies++;
        inventory.append(file + "\t" + line(m) + "\t" + method + "\t"
            + (binding ? "native" : whole ? "return-body" : direct > 0 ? "partial" : "manual")
            + "\t" + direct + "\n");
        direct = outer;
        method = previous;
        whole = wasWhole;
        return null;
    }

    @Override public Void scan(Tree t, Void unused) {
        if (method != null && t instanceof ExpressionTree e && !(t instanceof IdentifierTree)
                && !(t instanceof LiteralTree) && !(t instanceof ParenthesizedTree)) {
            var path = new TreePath(getCurrentPath(),t);
            var kernel = new Kernel();
            try {
                String c = kernel.emit(path);
                if (kernel.operations > 0 && !kernel.inputs.isEmpty()) {
                    generate(kernel,e,c,kernel.kind(path));
                    TreePath p = getCurrentPath();
                    while (p.getLeaf() instanceof ParenthesizedTree) p = p.getParentPath();
                    if (!kernel.captures && p.getLeaf() instanceof ReturnTree
                            && p.getParentPath().getLeaf() instanceof BlockTree b && b.getStatements().size() == 1
                            && p.getParentPath().getParentPath().getLeaf() instanceof MethodTree m
                            && m.getReturnType().toString().equals(kernel.kind(path).toString().toLowerCase(Locale.ROOT))
                            && !m.getModifiers().getFlags().contains(Modifier.SYNCHRONIZED)) whole = true;
                    return null;
                }
            } catch (Unsupported unsupported) { /* keep looking below an Android boundary */ }
        }
        return super.scan(t,unused);
    }

    void generate(Kernel kernel, ExpressionTree e, String c, TypeKind kind) {
        String id = "gp_" + kernels, where = file + ":" + line(e);
        StringJoiner args = new StringJoiner(", "), params = new StringJoiner(", ");
        StringJoiner jargs = new StringJoiner(", "), jparams = new StringJoiner(", ");
        int i = 0;
        for (var v : kernel.inputs.values()) {
            TypeKind k = v.asType().getKind();
            String x = "x[" + i + "]";
            jparams.add(v.asType() + " " + v.getSimpleName());
            params.add(ctype(k) + " p" + i++);
            if (k == TypeKind.BOOLEAN) x = "((" + x + " & 1) != 0)";
            if (k == TypeKind.FLOAT) {
                jargs.add("Float.intBitsToFloat(" + x + ")");
                args.add("gp_float(" + x + ")");
            } else {
                args.add(x);
                jargs.add(x);
            }
        }
        String type = kind.toString().toLowerCase(Locale.ROOT);
        header.append("// " + where + " " + method + "\nGP " + ctype(kind) + " " + id +
            "(" + params + ") { return " + c + "; }\n");
        java.append("static " + type + " " + id + "(" + jparams + ") {\n");
        for (var v : kernel.constants.values()) {
            var value = v.getConstantValue();
            String text = value instanceof Float f ? Float.toHexString(f) + "f" : value.toString();
            java.append("final " + v.asType() + " " + v.getSimpleName() + " = " + text + ";\n");
        }
        // Have javac evaluate the source expression, independently of C lowering.
        java.append("return " + e + ";\n}\n");
        String j = id + "(" + jargs + ")", n = id + "(" + args + ")";
        if (kind == TypeKind.FLOAT) { j = "Float.floatToIntBits("+j+")"; n = "gp_bits("+n+")"; }
        if (kind == TypeKind.BOOLEAN) j += " ? 1 : 0";
        oracle.append("output.putInt(" + j + ");\n");
        nativeCalls.append("dst[" + kernels + "] = " + n + ";\n");
        index.append(id + "\t" + file + "\t" + line(e) + "\t" + method + "\t" + jparams +
            "\t" + e.toString().replaceAll("\\s+"," ") + "\n");
        kernels++;
        direct++;
    }

    void write(Path out) throws IOException {
        if (kernels == 0) throw new IllegalStateException("no convertible expressions");
        Files.writeString(out.resolve("methods.tsv"), inventory);
        Files.writeString(out.resolve("kernels.tsv"), index);
        Files.writeString(out.resolve("candidates.h"), """
            // Generated from Android sources by tools/port/migrate.sh. Review before using.
            #pragma once
            #include "semantics.h"
            """ + header);
        Files.writeString(out.resolve("eval.h"), """
            #include "candidates.h"
            enum { RESULTS=%d, INPUTS=%d, WIDTH=INPUTS+RESULTS, ROWS=%d };
            GP void evaluate(const int *x, int *dst) {
            %s}
            GP int mismatch(const int *x) {
                int dst[RESULTS], errors=0;
                evaluate(x,dst);
                for (int i=0;i<RESULTS;i++) errors += dst[i]!=x[INPUTS+i];
                return errors;
            }
            """.formatted(kernels,LANES,ROWS,nativeCalls));
        Files.writeString(out.resolve("Samples.java"), """
            import java.nio.*;
            import java.nio.file.*;
            final class Samples {
            %s
            public static void main(String[] args) throws Exception {
                var rng = new java.util.Random(9013);
                int[] x = new int[%d];
                int[] edge = {0,1,-1,31,32,-32,255,256,Integer.MAX_VALUE,Integer.MIN_VALUE,
                    0x3f000000,0xbf000000,0x3f800000,0xbf800000,0x7fc00000,0x7f800000,0xff800000,0x00800000};
                var output = ByteBuffer.allocate((x.length+%d)*4).order(ByteOrder.LITTLE_ENDIAN);
                try(var file = new java.io.BufferedOutputStream(Files.newOutputStream(Path.of(args[0])))) {
                for(int row=0; row<%d; ++row) {
                    output.clear();
                    for(int i=0;i<x.length;i++) {
                        x[i] = row<edge.length ? edge[row] : row<1024 ? edge[rng.nextInt(edge.length)] :
                            switch (row & 3) {
                                case 0 -> rng.nextInt(16384)-8192;
                                case 1 -> Float.floatToIntBits((rng.nextInt(65536)-32768)/16f);
                                default -> rng.nextInt();
                            };
                        output.putInt(x[i]);
                    }
            %s
                    file.write(output.array());
                }
                }
            }
            }
            """.formatted(java,LANES,kernels,ROWS,oracle));
    }

    public static void main(String[] args) throws Exception {
        Path out = Path.of(args[0]);
        var compiler = ToolProvider.getSystemJavaCompiler();
        var paths = new ArrayList<Path>();
        for (String dir : List.of("src","legacy/src","legacy/modern"))
            try (var files = Files.walk(Path.of(dir))) {
                paths.addAll(files.filter(p -> p.toString().endsWith(".java")).sorted().toList());
            }
        int sources = paths.size();
        paths.add(Path.of(args[2]));
        paths.add(Path.of(args[3]));
        try (var files = compiler.getStandardFileManager(null,null,null)) {
            var diagnostics = new DiagnosticCollector<JavaFileObject>();
            var task = (JavacTask)compiler.getTask(null,files,diagnostics,
                List.of("-proc:none","-classpath",args[1],"-source","11","-target","11"),null,
                files.getJavaFileObjectsFromPaths(paths));
            var units = task.parse();
            task.analyze();
            var errors = diagnostics.getDiagnostics().stream().filter(d -> d.getKind()==Diagnostic.Kind.ERROR).toList();
            if (!errors.isEmpty()) throw new IllegalStateException(errors.toString());
            var generator = new Extract(Trees.instance(task));
            for (var unit : units) {
                generator.file = unit.getSourceFile().getName();
                if (generator.file.endsWith("/R.java")) continue;
                generator.scan(unit,null);
            }
            generator.write(out);
            System.out.printf("%d sources, %d methods (%d native), %d scalar kernels, %d complete return bodies%n",
                sources,generator.methods,generator.bindings,generator.kernels,generator.bodies);
        }
    }
}
