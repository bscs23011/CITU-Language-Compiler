FUNC main()
DECL marks adad
PRINT "Enter marks: "
READ marks
t1 = marks < 0
t2 = marks > 100
t3 = t1 ya t2
IFFALSE t3 GOTO L1
PRINT "Invalid marks\n"
GOTO L2
LABEL L1
t4 = marks >= 50
IFFALSE t4 GOTO L3
PRINT "Pass\n"
GOTO L4
LABEL L3
PRINT "Fail\n"
LABEL L4
LABEL L2
EXIT
ENDFUNC main
