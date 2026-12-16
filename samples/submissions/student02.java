import java.util.Scanner;

public class Main {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        int n = in.nextInt();
        int[] marks = new int[n];
        for (int i = 0; i < n; i++) {
            marks[i] = in.nextInt();
        }
        report(marks);
    }

    static void report(int[] marks) {
        System.out.println("Average: " + java.util.Arrays.stream(marks).average().orElse(0));
        System.out.println("Highest: " + java.util.Arrays.stream(marks).max().orElse(0));
        System.out.println("Passed: " + java.util.Arrays.stream(marks).filter(x -> x >= 40).count());
        java.util.Arrays.stream(marks).forEach(x -> System.out.println(x + " " + "FFFFCCBBAA".charAt(Math.min(x / 10, 9))));
    }
}
